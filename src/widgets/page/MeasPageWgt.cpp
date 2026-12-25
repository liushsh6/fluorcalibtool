#include "edition.hpp"
#include "MeasPageWgt.h"
#include "database/calibfit/fluor/SignalSamples.hpp"

#include "database/calibfit/core/ItemLimits.hpp"
#include <QDebug>
#include <QFileDialog>
#include <QHeaderView>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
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
constexpr int kSolutionCount = int(calibfit::ItemLimits::max_points);
constexpr int kAllSolubRow = 0; // 溶液列表第 0 行表示“全部溶液”

} // namespace

MeasPageWgt::MeasPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::MeasPageWgt) {
  ui->setupUi(this);

  initUi();
  initModel();
  applyEditionUi();
  connect(
      &ItemEditSession::instance(), &ItemEditSession::committed, this,
      [this](const IdMap &ids) { m_measurementModel->remapRecordIds(ids); });
}

void MeasPageWgt::applyEditionUi() {
#if FLUORCALIBTOOL_LITE
  ui->groupBox_7->hide();
  auto *layout = ui->gridLayout_5;
  for (auto *box : {ui->groupBox_7, ui->groupBox_8, ui->groupBoxDataCollect,
                    ui->groupBoxReagentCard_2, ui->groupBoxReagentCard})
    layout->removeWidget(box);
  layout->addWidget(ui->groupBox_8, 0, 0);
  layout->addWidget(ui->groupBoxDataCollect, 0, 1);
  layout->addWidget(ui->groupBoxReagentCard_2, 1, 0);
  layout->addWidget(ui->groupBoxReagentCard, 1, 1);
  layout->setColumnStretch(0, 2);
  layout->setColumnStretch(1, 1);
  layout->setColumnStretch(2, 0);
  layout->setRowStretch(0, 1);
  layout->setRowStretch(1, 2);
#endif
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
    m_measurementModel->clear();
    m_measurementModel->setResultHeaders({});
    m_statisModel->setRowCount(0);
    ui->chartWgt->removeAllRawData();
    setEnabled(false);
    return;
  }
  setEnabled(true);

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
  m_measurementModel->setResultHeaders(resultLabels);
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
    m_measurementModel->clear();
    ui->chartWgt->removeAllRawData();
    setEnabled(false);
    return;
  }
  setEnabled(true);

  // 移除老的数据
  m_measurementModel->clear();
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
void MeasPageWgt::updateSelection() {
  const auto rows = ui->tableViewData->selectionModel()->selectedRows();
  ui->chartWgt->setCurrentRow(rows.isEmpty() ? -1 : rows.first().row());
  ui->btnDelRows->setEnabled(!rows.isEmpty());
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
    DeviceServer::instance().cancelAcquisition(serialNumber);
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
    DeviceServer::instance().cancelAcquisition(serialNumber);
    return;
  }

  const int sampTypeRow = ui->listSampType->currentRow();
  const int solubRow = ui->listSlobIndex->currentRow();
  if (sampTypeRow < 0 || sampTypeRow >= itemPtr->sampleTypes.size() ||
      solubRow <= kAllSolubRow) {
    QMessageBox::warning(this, tr("提示"),
                         tr("请先选择具体的溶液序号再进行测量。"));
    DeviceServer::instance().cancelAcquisition(serialNumber);
    return;
  }
  const int solubIdx = solubRow - 1;

  const int nbytes = data.size();
  if (nbytes == 0 || static_cast<std::size_t>(nbytes) > kMaxRawBytes) {
    QMessageBox::warning(this, tr("警告"), tr("数据长度异常"));
    DeviceServer::instance().cancelAcquisition(serialNumber);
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
    DeviceServer::instance().cancelAcquisition(serialNumber);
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
    DeviceServer::instance().cancelAcquisition(serialNumber);
    return;
  }
  appendRawData(encoded, record.id);
  on_btnCalcResult_clicked();
}

void MeasPageWgt::initUi() {
  auto *allItem = new QListWidgetItem(tr("全部溶液"));
  allItem->setSizeHint(QSize(0, 27));
  ui->listSlobIndex->addItem(allItem);
  for (int i = 0; i < kSolutionCount; ++i) {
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
  m_measurementModel = new MeasurementTableModel(this);
  m_statisModel = new QStandardItemModel(0, 3, this);
  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});
  ui->tableViewStatis->setModel(m_statisModel);
  ui->tableViewStatis->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui->tableViewStatis->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  bindMeasurementTables(ui->tableViewData, ui->tableViewResult,
                        m_measurementModel);
  ui->tableViewData->setToolTip(tr("未处理的原始采样信号。"));
  ui->tableViewResult->setToolTip(
      tr("项目公式和C/T信号均由试剂峰值算法计算；各算法按自身规则处理本底。"));
  ui->tableViewResult->setItemDelegate(
      new DoubleSpinBoxDelegate(7, ui->tableViewResult));
  ui->tableViewStatis->setItemDelegate(
      new DoubleSpinBoxDelegate(7, ui->tableViewStatis));
  connect(ui->tableViewData->selectionModel(),
          &QItemSelectionModel::selectionChanged, this,
          &MeasPageWgt::updateSelection);
  updateSelection();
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

  row.analysis.algorithm = PeakAlgor(item->peakAlgor);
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
  if (rawData.size() < 4 ||
      !fluor_signal::decodeLittleEndian(
          reinterpret_cast<const uint8_t *>(bytes.constData()),
          size_t(bytes.size()), size_t(item->collectingPoints),
          kMaxSignalSamples, samples)) {
    row.analysis.error = "invalid_signal_length";
    row.resultCells.fill(kInvalidSignalResult,
                         item->subItems.size() + item->peaks.size());
    return row;
  }

  m_signalAnalyzer.analyze(samples.data(), samples.size(),
                           PeakAlgor(item->peakAlgor));
  row.analysis = m_signalAnalyzer.analysis();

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
  MeasurementTableModel::Row row;
  row.recordId = recordId;
  for (uint16_t value : computed.analysis.raw)
    row.raw.append(int(value));
  if (row.raw.isEmpty())
    row.raw.append(QStringLiteral("N/A"));
  for (int column = 0; column < computed.resultCells.size(); ++column) {
    const double value = computed.resultCells[column];
    row.results.append(std::isfinite(value) ? QVariant(value)
                                            : QVariant(QStringLiteral("N/A")));
    QString tooltip = SignalExport::number(value);
    if (column < computed.formulas.size() &&
        !computed.formulas[column].error.empty())
      tooltip = QString::fromStdString(computed.formulas[column].error);
    else if (!computed.analysis.complete)
      tooltip = QString::fromStdString(computed.analysis.error);
    row.tooltips.append(tooltip);
  }
  m_measurementModel->appendRow(std::move(row));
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

  const auto *igPtr = ItemEditSession::instance().hasItem()
                          ? &ItemEditSession::instance().current()
                          : nullptr;
  if (!igPtr ||
      std::none_of(igPtr->subItems.cbegin(), igPtr->subItems.cend(),
                   [](const SubItemPo &sub) { return sub.id != 0; })) {
    QMessageBox::warning(this, tr("警告"), tr("请先配置有效检测项目。"));
    return;
  }

  if (!DeviceServer::instance().sendSignalAcq(
          client->ip, static_cast<uint32_t>(igPtr->collectingPoints),
          static_cast<uint32_t>(ui->sbxCount->value()),
          static_cast<uint32_t>(ui->sbxInterval->value() * 1000))) {
    qWarning() << "Measurement command could not be sent";
    QMessageBox::warning(this, tr("警告"), tr("发送测量命令失败"));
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
  QSet<EntityId> ids;
  for (const auto &row : rows)
    ids.insert(m_measurementModel->recordId(row.row()));
  QMessageBox confirmation(QMessageBox::Question, tr("删除数据"),
                           tr("确定删除选中行的数据吗？"),
                           QMessageBox::Yes | QMessageBox::No, this);
  confirmation.button(QMessageBox::Yes)->setText(tr("删除"));
  confirmation.button(QMessageBox::No)->setText(tr("取消"));
  confirmation.setDefaultButton(QMessageBox::No);
  confirmation.setEscapeButton(QMessageBox::No);
  if (confirmation.exec() != QMessageBox::Yes)
    return;
  auto next = session.current();
  auto &records = next.measurements;
  records.erase(
      std::remove_if(records.begin(), records.end(),
                     [&](const RawDataPo &r) { return ids.contains(r.id); }),
      records.end());
  QString error;
  if (!session.replaceWorking(std::move(next), &error)) {
    QMessageBox::warning(this, tr("删除失败"), error);
    return;
  }
  for (int row = m_measurementModel->rowCount() - 1; row >= 0; --row)
    if (ids.contains(m_measurementModel->recordId(row))) {
      ui->chartWgt->removeOneRawData(row);
      m_measurementModel->removeRow(row);
    }
  on_btnCalcResult_clicked();
  updateSelection();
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
  for (int col = 0; col < m_measurementModel->resultColumnCount(); ++col) {
    std::vector<double> values;
    for (int row = 0; row < m_measurementModel->rowCount(); ++row) {
      bool ok = false;
      const double value =
          m_measurementModel->resultValue(row, col).toDouble(&ok);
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

bool MeasPageWgt::solutionMeanResponses(const QVector<int> &projectRows,
                                        QVector<QVector<double>> &out,
                                        QString *error) {
  if (error) error->clear();
  const auto &session = ItemEditSession::instance();
  const int sampleRow = ui->listSampType->currentRow();
  const auto fail = [&](const QString &message) {
    if (error) *error = message;
    return false;
  };
  if (!session.hasItem())
    return fail(tr("项目数据为空"));
  const auto &item = session.current();
  if (sampleRow < 0 || sampleRow >= item.sampleTypes.size() ||
      projectRows.isEmpty() ||
      std::any_of(projectRows.cbegin(), projectRows.cend(), [&](int row) {
        return row < 0 || row >= item.subItems.size();
      }))
    return fail(tr("请先选择有效的样本类型和检测项目。"));
  const auto sampleId = item.sampleTypes[sampleRow].id;
  using Solutions = std::array<std::vector<double>, kSolutionCount>;
  QVector<Solutions> grouped(projectRows.size());
  bool any = false;
  for (const auto &record : item.measurements) {
    if (record.sampleTypeId != sampleId)
      continue;
    if (record.solutionIndex < 0 || record.solutionIndex >= kSolutionCount)
      return fail(tr("实验记录的溶液序号超出拟合点范围。"));
    QString reason;
    const auto payload = waveform(record, &reason);
    if (!reason.isEmpty())
      return fail(reason);
    const auto result = computeRawData(payload);
    for (int i = 0; i < projectRows.size(); ++i)
      grouped[i][record.solutionIndex].push_back(
          result.formulas.value(projectRows[i], FormulaCalculation{}).result);
    any = true;
  }
  if (!any)
    return fail(tr("当前样本类型没有可用于拟合的实验数据。"));

  QVector<QVector<double>> means(projectRows.size(),
                                QVector<double>(kSolutionCount, kInvalidSignalResult));
  for (int project = 0; project < projectRows.size(); ++project) {
    for (int i = 0; i < kSolutionCount; ++i) {
      if (grouped[project][i].empty())
        continue;
      means[project][i] = SignalExport::statistics(grouped[project][i]).mean;
      if (!std::isfinite(means[project][i]))
        return fail(item.subItems[projectRows[project]].name + ": " +
            tr("溶液%1没有有效的反应度，无法转入拟合。").arg(i + 1));
    }
  }
  out = std::move(means);
  return true;
}

void MeasPageWgt::on_commandLinkButton_clicked() {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem()) return;
  const auto &item = session.current();
  const int sampleRow = ui->listSampType->currentRow();
  if (sampleRow < 0 || sampleRow >= item.sampleTypes.size() ||
      item.subItems.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("请先选择有效的样本类型和检测项目。"));
    return;
  }
  QVector<int> projectRows;
  QVector<int> curveRows;
  if (item.subItems.size() == 1 && item.curves.isEmpty()) {
    projectRows.append(0);
    curveRows.append(-1);
  } else {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("按溶液序号去拟合"));
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(6);
    auto *form = new QFormLayout;
    form->setVerticalSpacing(6);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->addLayout(form);

    const auto sampleId = item.sampleTypes[sampleRow].id;
    QVector<QComboBox *> selectors;
    for (const auto &sub : item.subItems) {
      auto *combo = new QComboBox(&dialog);
      combo->setObjectName(QStringLiteral("fittingTargetCurve"));
      combo->addItem(tr("不导入"), -2);
      for (int i = 0; i < item.curves.size(); ++i)
        combo->addItem(item.curves[i].name, i);
      combo->addItem(tr("新增拟合曲线"), -1);
      int preferred = -1;
      for (const auto &binding : item.bindings) {
        if (binding.sampleTypeId != sampleId || binding.subItemId != sub.id)
          continue;
        for (int i = 0; i < item.curves.size(); ++i)
          if (item.curves[i].id == binding.curveId) {
            preferred = i;
            break;
          }
        break;
      }
      combo->setCurrentIndex(combo->findData(preferred));
      selectors.append(combo);
      form->addRow(sub.name, combo);
    }

    auto *hint = new QLabel(&dialog);
    layout->addWidget(hint);
    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    const auto updateSelection = [&] {
      QSet<int> used;
      int selected = 0, newCurves = 0;
      bool duplicate = false;
      for (const auto *combo : selectors) {
        const int target = combo->currentData().toInt();
        if (target == -2)
          continue;
        ++selected;
        if (target == -1)
          ++newCurves;
        else {
          duplicate |= used.contains(target);
          used.insert(target);
        }
      }
      const bool tooMany = newCurves > 0 &&
          item.curves.size() + newCurves > int(calibfit::ItemLimits::max_fittings);
      hint->setText(duplicate ? tr("多个检测项目不能写入同一条目标曲线。")
                   : tooMany ? tr("曲线数量超出上限。")
                             : tr("有实验数据的对应行将被替换，其他行保留。"));
      buttons->button(QDialogButtonBox::Ok)->setEnabled(selected > 0 && !duplicate && !tooMany);
    };
    for (auto *combo : selectors)
      connect(combo, qOverload<int>(&QComboBox::currentIndexChanged),
              &dialog, updateSelection);
    updateSelection();
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.setMinimumWidth(420);
    dialog.adjustSize();
    if (dialog.exec() != QDialog::Accepted)
      return;
    for (int i = 0; i < selectors.size(); ++i) {
      const int target = selectors[i]->currentData().toInt();
      if (target == -2)
        continue;
      projectRows.append(i);
      curveRows.append(target);
    }
  }

  QVector<QVector<double>> means;
  QString error;
  if (!solutionMeanResponses(projectRows, means, &error)) {
    QMessageBox::warning(this, tr("提示"), error);
    return;
  }
  // Persist measurements before leaving; a discard must never be followed
  // by transferring the discarded experimental results.
  if (session.isDirty() && !save()) return;
  emit fittingRequested(curveRows, means);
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

  const QStringList labels = m_measurementModel->resultHeaders();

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
          SignalExport::signalTable(stream, tr("原始数据"), analyses);
          SignalExport::algorithmTable(stream, analyses);
          SignalExport::peakTraceTable(stream, analyses);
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
