#include "MeasPageWgt.h"

#include "database/calibfit/core/ItemLimits.hpp"
#include <QDebug>
#include <QFileDialog>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMap>
#include <QMessageBox>
#include <QAbstractButton>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QStringList>
#include <QStandardItem>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "database/item/ItemValidation.h"
#include "database/show/EnumMappings.h"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "middle/service/SignalExport.h"
#include "public/network/DeviceServer.h"
#include "ui_MeasPageWgt.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "widgets/widget/ModuleEditGuard.h"
#include "widgets/widget/delegate/DoubleSpinBoxDelegate.h"

namespace {

constexpr int kMaxUiPeaks = static_cast<int>(kMaxPeaks);
constexpr std::size_t kMaxRawBytes = calibfit::ItemLimits::signal_data_bytes;
constexpr int kAllSolubRow = 0; // 溶液列表第 0 行表示“全部溶液”

} // namespace

MeasPageWgt::MeasPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::MeasPageWgt) {
  ui->setupUi(this);

  initUi();
  initModel();
  connect(&ItemEditSession::instance(), &ItemEditSession::committed, this,
          [this](const IdMap &ids) {
            for (auto *model : {m_dataModel, m_resultModel})
              for (int row = 0; row < model->rowCount(); ++row)
                for (int col = 0; col < model->columnCount(); ++col) {
                  auto *item = model->item(row, col);
                  if (!item)
                    continue;
                  const auto id = item->data(Qt::UserRole).toLongLong();
                  const auto assigned = ids.constFind(id);
                  if (assigned != ids.cend())
                    item->setData(QVariant::fromValue(assigned.value()),
                                  Qt::UserRole);
                }
          });
}

MeasPageWgt::~MeasPageWgt() { delete ui; }

void MeasPageWgt::applyTheme(ThemeMode theme) {
  IPageWidget::applyTheme(theme);
  if (ui && ui->chartWgt)
    ui->chartWgt->applyTheme(theme);
}

void MeasPageWgt::onEnter(EPageModel) {
  resumeSampling();
  const auto *ptr = ItemEditSession::instance().hasItem()
                        ? &ItemEditSession::instance().current()
                        : nullptr;
  if (!ptr) {
    m_dataModel->removeRows(0, m_dataModel->rowCount());
    m_resultModel->removeRows(0, m_resultModel->rowCount());
    m_resultModel->setColumnCount(0);
    m_statisModel->setRowCount(0);
    ui->chartWgt->removeAllRawData();
    setEnabled(false);
    return;
  }

  // Results are formulas first, then configured peak signals (C, T1...T5).
  QStringList resultLabels;
  const int subCount = std::min(kMaxSubItems, ptr->subItems.size());
  resultLabels.reserve(subCount + ptr->peaks.size());
  for (int i = 0; i < subCount; ++i) {
    const auto &sub = ptr->subItems.at(i);
    QString expression = EnumMappings::toText(FormulaType(sub.formulaType));
    expression.replace(QStringLiteral("P1"),
                       EnumMappings::toText(PeakType(sub.p1)));
    expression.replace(QStringLiteral("P2"),
                       EnumMappings::toText(PeakType(sub.p2)));
    expression.replace(QStringLiteral("P3"),
                       EnumMappings::toText(PeakType(sub.p3)));
    expression.remove(' ');
    resultLabels << expression;
  }
  for (int i = 0; i < kMaxUiPeaks; ++i) {
    const auto type = static_cast<PeakType>(i);
    if (std::any_of(ptr->peaks.cbegin(), ptr->peaks.cend(),
                    [type](const PeakPo &peak) {
                      return peak.peakType == qint64(type);
                    }))
      resultLabels << tr("%1信号").arg(EnumMappings::toText(type));
  }
  m_resultModel->setColumnCount(resultLabels.size());
  m_resultModel->setHorizontalHeaderLabels(resultLabels);
  m_statisModel->setRowCount(resultLabels.size());
  m_statisModel->setVerticalHeaderLabels(resultLabels);

  ui->listSlobIndex->blockSignals(true);
  ui->listSlobIndex->setCurrentRow(kAllSolubRow);
  ui->listSlobIndex->blockSignals(false);

  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  for (int i = 0; i < ptr->sampleTypes.size(); ++i) {
    const auto &stPtr = ptr->sampleTypes.at(i);
    ui->listSampType->addItem(EnumMappings::toText(SampType(stPtr.sampleType)));
  }
  ui->listSampType->setCurrentRow(ptr->sampleTypes.isEmpty() ? -1 : 0);
  ui->listSampType->blockSignals(false);

  ui->chartWgt->setPointCount(static_cast<int>(ptr->collectingPoints));
  ui->chartWgt->setPeakVect(ptr->peaks);
  ui->chartWgt->setPeakAlgor(static_cast<int>(ptr->peakAlgor));
  onSwitchRawData();
}

bool MeasPageWgt::onLeave(EPageModel) {
  m_leaving = true;
  disconnect(&DeviceServer::instance(), nullptr, this, nullptr);
  if (finishEditing(true))
    return true;
  resumeSampling();
  return false;
}
void MeasPageWgt::resumeSampling() {
  m_leaving = false;
  connect(&DeviceServer::instance(), &DeviceServer::signalAcqReceivedFromDevice,
          this, &MeasPageWgt::onSignalAcqReceived, Qt::UniqueConnection);
}
bool MeasPageWgt::save() { return finishEditing(false); }
bool MeasPageWgt::finishEditing(bool leaving) {
  finishActiveEditor(this);
  const auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return true;
  return finishModuleEditing(
      this,
      validateModuleInputs(session.current(), ValidationModule::Measurement)
          .userMessage(),
      session.isDirty(), leaving, tr("继续实验"));
}
void MeasPageWgt::giveUp() {
  ItemEditSession::instance().discard();
  IPageWidget::giveUp();
  if (!m_leaving)
    onEnter(ETest);
}
QByteArray MeasPageWgt::waveform(const RawDataPo &record,
                                 QString *error) const {
  if (record.id < 0)
    return record.newPayload;
  QByteArray payload;
  if (!ItemRepository::instance().readWaveform(record.id, payload, error))
    return {};
  return payload;
}

void MeasPageWgt::onSwitchRawData() {
  const auto *ptr = ItemEditSession::instance().hasItem()
                        ? &ItemEditSession::instance().current()
                        : nullptr;
  const int sampTypeRow = ui->listSampType->currentRow();
  const int solubRow = ui->listSlobIndex->currentRow();
  if (!ptr || sampTypeRow < 0 || sampTypeRow >= ptr->sampleTypes.size() ||
      solubRow < 0) {
    m_dataModel->removeRows(0, m_dataModel->rowCount());
    m_resultModel->removeRows(0, m_resultModel->rowCount());
    ui->chartWgt->removeAllRawData();
    setEnabled(false);
    return;
  }
  setEnabled(true);

  // 移除老的数据
  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  ui->chartWgt->removeAllRawData();

  // 设置新的数据
  const bool showAll = (solubRow == kAllSolubRow);
  const int solubIdx = solubRow - 1;
  const auto sampleId = ptr->sampleTypes.at(sampTypeRow).id;
  for (const auto &record : ptr->measurements) {
    if (record.sampleTypeId != sampleId ||
        (!showAll && record.solutionIndex != solubIdx))
      continue;
    QString error;
    const auto payload = waveform(record, &error);
    if (!error.isEmpty()) {
      QMessageBox::warning(this, tr("读取失败"), error);
      continue;
    }
    appendRawData(payload, record.id);
  }
  on_btnCalcResult_clicked();
}
void MeasPageWgt::onSelectModel(const QItemSelection &selected,
                                const QItemSelection &deselected) {
  const auto *src = qobject_cast<QItemSelectionModel *>(sender());
  if (!src)
    return;
  auto *dst = (src == ui->tableViewData->selectionModel())
                  ? ui->tableViewResult->selectionModel()
                  : ui->tableViewData->selectionModel();
  // Each view has a different model: translate selections to destination rows.
  const QSignalBlocker blocker(dst);
  for (const auto &range : deselected)
    for (int row = range.top(); row <= range.bottom(); ++row) {
      const auto index = dst->model()->index(row, 0);
      if (index.isValid())
        dst->select(index,
                    QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
    }
  for (const auto &range : selected)
    for (int row = range.top(); row <= range.bottom(); ++row) {
      const auto index = dst->model()->index(row, 0);
      if (index.isValid())
        dst->select(index,
                    QItemSelectionModel::Select | QItemSelectionModel::Rows);
    }
  const auto selectedRows = ui->tableViewData->selectionModel()->selectedRows();
  ui->chartWgt->setCurrentRow(
      selectedRows.isEmpty() ? -1 : selectedRows.first().row());
  ui->btnDelRows->setEnabled(!selectedRows.isEmpty());
}
void MeasPageWgt::onSignalAcqReceived(QByteArray data, uint32_t sampleCount,
                                      bool compressed, QString serialNumber) {
  if (m_leaving)
    return;

  if (serialNumber !=
      ClientOnlineDlg::selectedClient().value_or(ClientInfo{}).serialNumber) {
    return;
  }

  if (compressed) {
    qWarning() << "Measurement rejected compressed acquisition";
    QMessageBox::warning(this, tr("警告"), tr("暂不支持压缩采样数据"));
    emit changeEnable(true);
    return;
  }

  const auto *itemPtr = ItemEditSession::instance().hasItem()
                            ? &ItemEditSession::instance().current()
                            : nullptr;
  if (!itemPtr)
    return;

  const uint32_t requestedPointCount =
      static_cast<uint32_t>(itemPtr->collectingPoints);
  const quint64 expectedByteCount =
      static_cast<quint64>(requestedPointCount) * sizeof(uint16_t);
  if (sampleCount != requestedPointCount ||
      static_cast<quint64>(data.size()) != expectedByteCount) {
    qWarning() << "Measurement signal size mismatch, expected points:"
               << requestedPointCount << "received:" << sampleCount
               << "bytes:" << data.size();
    QMessageBox::warning(
        this, tr("警告"),
        tr("采样点数或数据长度不一致：请求 %1 点（%2 字节），返回 %3 "
           "点（%4 字节）。")
            .arg(requestedPointCount)
            .arg(expectedByteCount)
            .arg(sampleCount)
            .arg(data.size()));
    emit changeEnable(true);
    return;
  }

  const int sampTypeRow = ui->listSampType->currentRow();
  const int solubRow = ui->listSlobIndex->currentRow();
  if (sampTypeRow < 0 || sampTypeRow >= itemPtr->sampleTypes.size() ||
      solubRow <= kAllSolubRow) {
    QMessageBox::warning(this, tr("提示"),
                         tr("请先选择具体的溶液序号再进行测量。"));
    emit changeEnable(true);
    return;
  }
  const int solubIdx = solubRow - 1;

  int nbytes = std::min(data.size(), static_cast<int>(kMaxRawBytes));
  if (sampleCount > 0) {
    const int declaredBytes =
        static_cast<int>(std::min<uint32_t>(sampleCount, kMaxRawBytes / 2) * 2);
    nbytes = std::min(nbytes, declaredBytes);
  }
  nbytes -= nbytes % 2;
  if (nbytes <= 0) {
    QMessageBox::warning(this, tr("警告"), tr("数据长度异常"));
    return;
  }

  QByteArray encoded;
  encoded.resize(nbytes + 4);
  encoded[0] = encoded[1] = encoded[2] = encoded[3] = 0;
  std::memcpy(encoded.data() + 4, data.constData(),
              static_cast<size_t>(nbytes));

  auto next = *itemPtr;
  if (std::none_of(next.subItems.cbegin(), next.subItems.cend(),
                   [](const SubItemPo &sub) { return sub.id != 0; })) {
    QMessageBox::warning(this, tr("采样失败"), tr("请先配置有效检测项目。"));
    emit changeEnable(true);
    return;
  }
  TemporaryIdAllocator ids(next);
  RawDataPo record;
  record.id = ids.next();
  record.newPayload = encoded;
  record.solutionIndex = solubIdx;
  record.sampleTypeId = next.sampleTypes.at(sampTypeRow).id;
  next.measurements.append(record);
  QString error;
  if (!ItemEditSession::instance().replaceWorking(std::move(next), &error)) {
    qWarning() << "Measurement could not be saved:" << error;
    QMessageBox::warning(this, tr("采样失败"), error);
    emit changeEnable(true);
    return;
  }
  onSwitchRawData();

  m_runTimes++;
  if (m_runTimes == ui->sbxCount->value()) {
    qInfo() << "Measurement completed, frames:" << m_runTimes
            << "points per frame:" << sampleCount;
    emit changeEnable(true);
  }
}

void MeasPageWgt::initUi() {
  auto *allItem = new QListWidgetItem(tr("全部溶液"));
  allItem->setSizeHint(QSize(0, 27));
  ui->listSlobIndex->addItem(allItem);
  for (int i = 0; i < 16; ++i) {
    auto *item = new QListWidgetItem(tr("溶液%1").arg(i + 1));
    item->setSizeHint(QSize(0, 27));
    ui->listSlobIndex->addItem(item);
  }

  connect(ui->listSlobIndex, &QListWidget::currentRowChanged, this,
          &MeasPageWgt::onSwitchRawData);
  connect(ui->listSampType, &QListWidget::currentRowChanged, this,
          &MeasPageWgt::onSwitchRawData);
}

void MeasPageWgt::initModel() {
  m_dataModel = new QStandardItemModel(0, 600, this);
  m_resultModel = new QStandardItemModel(0, 0, this);
  m_statisModel = new QStandardItemModel(0, 3, this);

  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});

  ui->tableViewStatis->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  for (int i = 0; i < m_dataModel->columnCount(); ++i)
    m_dataModel->setHeaderData(i, Qt::Horizontal, QString::number(i));
  ui->tableViewData->setModel(m_dataModel);
  ui->tableViewData->setToolTip(tr("未处理的原始采样信号。"));
  ui->tableViewResult->setToolTip(
      tr("项目公式和C/T信号均由试剂峰值算法计算；是否去本底由试剂配置决定。"));
  for (auto *table :
       {ui->tableViewData, ui->tableViewResult, ui->tableViewStatis})
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui->tableViewResult->setModel(m_resultModel);
  ui->tableViewStatis->setModel(m_statisModel);
  for (auto *table : {ui->tableViewData, ui->tableViewResult}) {
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
  }
  ui->btnDelRows->setEnabled(false);

  ui->tableViewResult->setItemDelegate(new DoubleSpinBoxDelegate(7));

  auto *statDelegate = new DoubleSpinBoxDelegate(7);
  statDelegate->setRange(0, 65535);
  ui->tableViewStatis->setItemDelegate(statDelegate);

  ui->tableViewResult->verticalHeader()->hide();

  ui->tableViewData->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  ui->tableViewResult->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

  // 同步选中
  auto *selectionModel = ui->tableViewData->selectionModel();
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &MeasPageWgt::onSelectModel);
  selectionModel = ui->tableViewResult->selectionModel();
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &MeasPageWgt::onSelectModel);

  // 同步滑块
  auto sbData = ui->tableViewData->verticalScrollBar();
  auto sbResult = ui->tableViewResult->verticalScrollBar();
  connect(sbData, &QScrollBar::valueChanged, this, [sbResult](int v) {
    if (sbResult->value() != v)
      sbResult->setValue(v);
  });
  connect(sbResult, &QScrollBar::valueChanged, this, [sbData](int v) {
    if (sbData->value() != v)
      sbData->setValue(v);
  });
}

MeasPageWgt::ComputedSignalRow
MeasPageWgt::computeRawData(const QByteArray &rawData) {
  ComputedSignalRow row;
  const auto *item = ItemEditSession::instance().hasItem()
                         ? &ItemEditSession::instance().current()
                         : nullptr;
  if (!item) {
    row.analysis.error = "missing_item";
    return row;
  }

  std::array<PeakInfo, kMaxPeaks> infos{};
  std::size_t peakCount = 0;
  for (const auto &peak : item->peaks) {
    if (peakCount >= infos.size())
      break;
    infos[peakCount++] = PeakInfo{
        PeakType(peak.peakType), static_cast<uint32_t>(peak.startPos),
        static_cast<uint32_t>(peak.endPos), static_cast<uint32_t>(peak.number)};
  }
  m_signalAnalyzer.setPeakInfo(peakCount ? infos.data() : nullptr, peakCount);

  // Stored waveforms and SignalAcq.data_le encode little-endian U16 samples.
  const auto bytes = rawData.mid(4);
  std::vector<uint16_t> samples;
  samples.reserve(size_t(bytes.size() / 2));
  for (int offset = 0; offset + 1 < bytes.size(); offset += 2)
    samples.push_back(qFromLittleEndian<quint16>(
        reinterpret_cast<const uchar *>(bytes.constData() + offset)));

  if (m_signalAnalyzer.findPeaksPos(samples.data(), samples.size()))
    m_signalAnalyzer.calcPeaksResult(PeakAlgor(item->peakAlgor),
                                     item->isRemoveBase);
  row.analysis = m_signalAnalyzer.analysis();
  if (!row.analysis.complete) {
    row.analysis.algorithm = PeakAlgor(item->peakAlgor);
    row.analysis.removeBaseline = item->isRemoveBase;
  }

  for (int i = 0; i < std::min(kMaxSubItems, item->subItems.size()); ++i) {
    const auto &sub = item->subItems[i];
    const auto formula = m_signalAnalyzer.evaluateFormula(
        PeakType(sub.p1), PeakType(sub.p2), PeakType(sub.p3),
        FormulaType(sub.formulaType));
    row.formulas.append(formula);
    row.resultCells << formula.result;
  }
  for (int i = 0; i < kMaxUiPeaks; ++i) {
    const auto type = static_cast<PeakType>(i);
    if (std::any_of(item->peaks.cbegin(), item->peaks.cend(),
                    [type](const PeakPo &peak) {
                      return peak.peakType == qint64(type);
                    }))
      row.resultCells << (row.analysis.complete
                              ? m_signalAnalyzer.peakResultBy(type)
                              : kInvalidSignalResult);
  }
  return row;
}

void MeasPageWgt::appendRawData(QByteArray rawData, EntityId recordId) {
  const auto computed = computeRawData(rawData);
  QList<QStandardItem *> dataItems;
  for (uint16_t value : computed.analysis.raw) {
    auto *item = new QStandardItem();
    item->setData(int(value), Qt::EditRole);
    item->setData(QVariant::fromValue(recordId), Qt::UserRole);
    dataItems.append(item);
  }
  if (dataItems.isEmpty()) {
    auto *item = new QStandardItem(QStringLiteral("N/A"));
    item->setData(QVariant::fromValue(recordId), Qt::UserRole);
    dataItems.append(item);
  }
  if (m_dataModel->columnCount() < dataItems.size()) {
    const int previousColumns = m_dataModel->columnCount();
    m_dataModel->setColumnCount(dataItems.size());
    for (int i = previousColumns; i < dataItems.size(); ++i)
      m_dataModel->setHeaderData(i, Qt::Horizontal, QString::number(i));
  }
  m_dataModel->appendRow(dataItems);
  QList<QStandardItem *> resultItems;
  for (double value : computed.resultCells) {
    auto *cell = new QStandardItem();
    cell->setData(std::isfinite(value) ? QVariant(value)
                                       : QVariant(QStringLiteral("N/A")),
                  Qt::EditRole);
    cell->setData(QVariant::fromValue(recordId), Qt::UserRole);
    const int column = resultItems.size();
    cell->setToolTip(SignalExport::number(value));
    if (column < computed.formulas.size() &&
        !computed.formulas[column].error.empty())
      cell->setToolTip(QString::fromStdString(computed.formulas[column].error));
    else if (!computed.analysis.complete)
      cell->setToolTip(QString::fromStdString(computed.analysis.error));
    resultItems.append(cell);
  }
  m_resultModel->appendRow(resultItems);
  ui->chartWgt->appendRawData(computed.analysis);
}

void MeasPageWgt::on_btnMeasure_clicked() {
  const auto client = ClientOnlineDlg::selectedClient();
  if (!client) {
    QMessageBox::warning(this, tr("警告"), tr("正在等待仪器主动连接..."));
    return;
  }

  if (ui->listSlobIndex->currentRow() <= kAllSolubRow) {
    QMessageBox::warning(this, tr("提示"),
                         tr("请先选择具体的溶液序号再进行测量。"));
    return;
  }

  m_runTimes = 0;
  emit changeEnable(false);

  const auto *igPtr = ItemEditSession::instance().hasItem()
                          ? &ItemEditSession::instance().current()
                          : nullptr;
  if (!igPtr ||
      std::none_of(igPtr->subItems.cbegin(), igPtr->subItems.cend(),
                   [](const SubItemPo &sub) { return sub.id != 0; })) {
    QMessageBox::warning(this, tr("警告"), tr("请先配置有效检测项目。"));
    emit changeEnable(true);
    return;
  }

  if (!DeviceServer::instance().sendSignalAcq(
          client->ip, static_cast<uint32_t>(igPtr->collectingPoints),
          static_cast<uint32_t>(ui->sbxCount->value()),
          static_cast<uint32_t>(ui->sbxInterval->value() * 1000))) {
    qWarning() << "Measurement command could not be sent";
    QMessageBox::warning(this, tr("警告"), tr("发送测量命令失败"));
    emit changeEnable(true);
  }
}

void MeasPageWgt::on_btnClearAll_clicked() {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return;
  QMessageBox confirmation(QMessageBox::Question, tr("删除数据"),
                           tr("你真的要删除当前表格的全部数据吗?"),
                           QMessageBox::Yes | QMessageBox::No, this);
  confirmation.button(QMessageBox::Yes)->setText(tr("清空数据"));
  confirmation.button(QMessageBox::No)->setText(tr("取消"));
  confirmation.setDefaultButton(QMessageBox::No);
  confirmation.setEscapeButton(QMessageBox::No);
  if (confirmation.exec() != QMessageBox::Yes)
    return;
  auto next = session.current();
  const int sample = ui->listSampType->currentRow();
  if (sample < 0 || sample >= next.sampleTypes.size())
    return;
  const auto sampleId = next.sampleTypes[sample].id;
  const int solution = ui->listSlobIndex->currentRow() - 1;
  auto &records = next.measurements;
  records.erase(std::remove_if(records.begin(), records.end(),
                               [=](const RawDataPo &r) {
                                 return r.sampleTypeId == sampleId &&
                                        (solution < 0 ||
                                         r.solutionIndex == solution);
                               }),
                records.end());
  QString error;
  if (!session.replaceWorking(std::move(next), &error))
    QMessageBox::warning(this, tr("删除失败"), error);
  onSwitchRawData();
}
void MeasPageWgt::on_btnDelRows_clicked() {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return;
  const auto rows = ui->tableViewData->selectionModel()->selectedRows();
  if (rows.isEmpty())
    return;
  QMessageBox confirmation(QMessageBox::Question, tr("删除数据"),
                           tr("确定删除选中行的数据吗？"),
                           QMessageBox::Yes | QMessageBox::No, this);
  confirmation.button(QMessageBox::Yes)->setText(tr("删除"));
  confirmation.button(QMessageBox::No)->setText(tr("取消"));
  confirmation.setDefaultButton(QMessageBox::No);
  confirmation.setEscapeButton(QMessageBox::No);
  if (confirmation.exec() != QMessageBox::Yes)
    return;
  QSet<EntityId> ids;
  for (const auto &row : rows)
    ids.insert(
        m_dataModel->index(row.row(), 0).data(Qt::UserRole).toLongLong());
  auto next = session.current();
  auto &records = next.measurements;
  records.erase(
      std::remove_if(records.begin(), records.end(),
                     [&](const RawDataPo &r) { return ids.contains(r.id); }),
      records.end());
  QString error;
  if (!session.replaceWorking(std::move(next), &error))
    QMessageBox::warning(this, tr("删除失败"), error);
  onSwitchRawData();
}
void MeasPageWgt::on_btnClearAllData_clicked() {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return;
  QMessageBox confirmation(QMessageBox::Question, tr("删除数据"),
                           tr("你真的要删除项目的所有实验数据吗?"),
                           QMessageBox::Yes | QMessageBox::No, this);
  confirmation.button(QMessageBox::Yes)->setText(tr("清空数据"));
  confirmation.button(QMessageBox::No)->setText(tr("取消"));
  confirmation.setDefaultButton(QMessageBox::No);
  confirmation.setEscapeButton(QMessageBox::No);
  if (confirmation.exec() != QMessageBox::Yes)
    return;
  auto next = session.current();
  next.measurements.clear();
  QString error;
  if (!session.replaceWorking(std::move(next), &error))
    QMessageBox::warning(this, tr("删除失败"), error);
  onSwitchRawData();
}

void MeasPageWgt::on_btnCalcResult_clicked() {
  for (int col = 0; col < m_resultModel->columnCount(); ++col) {
    std::vector<double> values;
    for (int row = 0; row < m_resultModel->rowCount(); ++row) {
      bool ok = false;
      const double value =
          m_resultModel->index(row, col).data(Qt::EditRole).toDouble(&ok);
      values.push_back(ok ? value : kInvalidSignalResult);
    }
    const auto stats = SignalExport::statistics(values);
    const std::array<double, 3> metrics{
        {stats.mean, stats.standardDeviation, stats.cv}};
    for (int i = 0; i < 3; ++i)
      m_statisModel->setData(m_statisModel->index(col, i),
                             SignalExport::number(metrics[i]));
  }
}

bool MeasPageWgt::exportData(const QString &filePath, QString *errorMessage) {
  const auto *item = ItemEditSession::instance().hasItem()
                         ? &ItemEditSession::instance().current()
                         : nullptr;
  if (!item) {
    if (errorMessage)
      *errorMessage = tr("项目数据为空");
    return false;
  }
  struct Group {
    QString name;
    QVector<QByteArray> data;
  };
  QVector<Group> groups;
  for (const auto &sample : item->sampleTypes) {
    const QString name = EnumMappings::toText(SampType(sample.sampleType));
    QMap<int, QVector<QByteArray>> solutions;
    for (const auto &raw : item->measurements) {
      if (raw.sampleTypeId != sample.id)
        continue;
      QString error;
      auto payload = waveform(raw, &error);
      if (!error.isEmpty()) {
        if (errorMessage)
          *errorMessage = error;
        return false;
      }
      solutions[raw.solutionIndex].append(std::move(payload));
    }
    for (auto it = solutions.cbegin(); it != solutions.cend(); ++it)
      groups.append(
          {name + " (" + tr("溶液%1").arg(it.key() + 1) + ")", it.value()});
  }
  if (groups.isEmpty()) {
    if (errorMessage)
      *errorMessage = tr("当前没有数据可以导出");
    return false;
  }

  QStringList labels;
  for (int col = 0; col < m_resultModel->columnCount(); ++col)
    labels << m_resultModel->headerData(col, Qt::Horizontal).toString();

  return SignalExport::save(
      filePath,
      [&](QTextStream &stream) {
        for (const auto &group : groups) {
          SignalExport::row(stream, {group.name});
          QVector<SignalAnalysis> analyses;
          SignalExport::Rows results;
          for (const auto &raw : group.data) {
            auto computed = computeRawData(raw);
            results.append(std::move(computed.resultCells));
            analyses.append(std::move(computed.analysis));
          }
          if (item->isRemoveBase) {
            SignalExport::signalTable(stream, tr("原始数据（未去本底）"),
                                      analyses);
            SignalExport::signalTable(stream, tr("原始数据（去本底）"),
                                      analyses, true);
          } else {
            SignalExport::signalTable(stream, tr("原始数据"), analyses);
          }
          SignalExport::results(stream, tr("计算结果"), labels, results);
          SignalExport::statisticsTable(stream, labels, results);
        }
      },
      errorMessage);
}

void MeasPageWgt::on_btnExport_clicked() {
  const auto path = QFileDialog::getSaveFileName(
      this, tr("导出"), QDir::homePath() + "/fluor_measure_table.csv",
      tr("CSV (*.csv)"));
  if (path.isEmpty())
    return;
  QString error;
  if (!exportData(path, &error)) {
    qWarning() << "Measurement CSV export failed:" << error;
    QMessageBox::warning(this, tr("导出失败"), error);
  } else {
    qInfo() << "Measurement CSV exported";
  }
}
