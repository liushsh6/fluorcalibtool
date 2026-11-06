#include "MeasPageWgt.h"

#include "database/calibfit/core/ItemLimits.hpp"
#include <QFileDialog>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QStandardItem>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/calibfit/result/ResultEngine.hpp"
#include "database/show/EnumMappings.h"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "middle/service/SignalExport.h"
#include "public/network/DeviceServer.h"
#include "ui_MeasPageWgt.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "widgets/widget/delegate/DoubleSpinBoxDelegate.h"

namespace {

constexpr int kMaxUiPeaks = static_cast<int>(kMaxPeaks);
constexpr int kMaxDisplaySubItems = kMaxSubItems;
constexpr int kPeakResultOffset = kMaxDisplaySubItems;
constexpr int kConcentrationOffset = kPeakResultOffset + kMaxUiPeaks;
constexpr int kInterpretationOffset =
    kConcentrationOffset + kMaxDisplaySubItems;
constexpr int kResultColumnCount = kInterpretationOffset + kMaxDisplaySubItems;
constexpr std::size_t kMaxRawBytes = calibfit::ItemLimits::signal_data_bytes;
constexpr int kAllSolubRow = 0; // 溶液列表第 0 行表示“全部溶液”

// 用 Item 的峰配置刷新 SignalAnalyzer 的峰窗口
void setAnalyzerPeakInfoFromItem(SignalAnalyzer &analyzer, const ItemPo *item) {
  std::array<PeakInfo, kMaxPeaks> infos{};
  std::size_t sz = 0;
  const auto &peaks = item->peaks;
  for (int i = 0; i < peaks.size() && sz < infos.size(); ++i) {
    const auto &p = peaks.at(i);
    infos[sz] = PeakInfo{
        PeakType(p.peakType), static_cast<uint32_t>(p.startPos),
        static_cast<uint32_t>(p.endPos), static_cast<uint32_t>(p.number)};
    ++sz;
  }

  analyzer.setPeakInfo(sz ? infos.data() : nullptr, sz);
}

} // namespace

MeasPageWgt::MeasPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::MeasPageWgt) {
  ui->setupUi(this);

  this->initUi();
  this->initModel();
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
  connect(&DeviceServer::instance(), &DeviceServer::signalAcqReceivedFromDevice,
          this, &MeasPageWgt::onSignalAcqReceived, Qt::UniqueConnection);
  const auto *ptr = ItemEditSession::instance().hasItem()
                        ? &ItemEditSession::instance().current()
                        : nullptr;
  if (!ptr) {
    m_dataModel->removeRows(0, m_dataModel->rowCount());
    m_resultModel->removeRows(0, m_resultModel->rowCount());
    ui->chartWgt->removeAllRawData();
    this->setEnabled(false);
    return;
  }

  QStringList resultLabels;
  resultLabels.reserve(kResultColumnCount);
  const int subCount = std::min(kMaxDisplaySubItems, ptr->subItems.size());
  for (int i = 0; i < kMaxDisplaySubItems; ++i) {
    if (i < subCount) {
      const auto *sub = &ptr->subItems.at(i);
      QString rstStr = EnumMappings::toText(
          FormulaType(sub->formulaType)); // "P1/(P2+P3)" 这种
      rstStr.replace(QStringLiteral("P1"),
                     EnumMappings::toText(PeakType(sub->p1)));
      rstStr.replace(QStringLiteral("P2"),
                     EnumMappings::toText(PeakType(sub->p2)));
      rstStr.replace(QStringLiteral("P3"),
                     EnumMappings::toText(PeakType(sub->p3)));
      rstStr.replace(" ", "");
      resultLabels << rstStr;
    } else {
      resultLabels << QStringLiteral("--");
    }
    ui->tableViewResult->setColumnHidden(i, i >= subCount);
    ui->tableViewStatis->setRowHidden(i, i >= subCount);
  }
  for (int i = 0; i < kMaxUiPeaks; ++i)
    resultLabels
        << tr("%1 信号值").arg(EnumMappings::toText(static_cast<PeakType>(i)));
  for (int i = 0; i < kMaxDisplaySubItems; ++i)
    resultLabels << (i < subCount ? tr("%1 浓度").arg(ptr->subItems[i].name)
                                  : QStringLiteral("--"));
  for (int i = 0; i < kMaxDisplaySubItems; ++i)
    resultLabels << (i < subCount ? tr("%1 结论").arg(ptr->subItems[i].name)
                                  : QStringLiteral("--"));
  m_resultModel->setHorizontalHeaderLabels(resultLabels);
  m_statisModel->setVerticalHeaderLabels(resultLabels);
  for (int i = kPeakResultOffset; i < kConcentrationOffset; ++i) {
    const auto type = static_cast<PeakType>(i - kPeakResultOffset);
    const bool configured = std::any_of(
        ptr->peaks.begin(), ptr->peaks.end(),
        [type](const PeakPo &peak) { return peak.peakType == qint64(type); });
    ui->tableViewResult->setColumnHidden(i, !configured);
    ui->tableViewStatis->setRowHidden(i, !configured);
  }
  for (int i = 0; i < kMaxDisplaySubItems; ++i) {
    ui->tableViewResult->setColumnHidden(kConcentrationOffset + i,
                                         i >= subCount);
    ui->tableViewResult->setColumnHidden(kInterpretationOffset + i,
                                         i >= subCount);
    ui->tableViewStatis->setRowHidden(kConcentrationOffset + i, i >= subCount);
    ui->tableViewStatis->setRowHidden(kInterpretationOffset + i, true);
  }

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
  this->onSwitchRawData();
}

bool MeasPageWgt::onLeave(EPageModel) {
  disconnect(&DeviceServer::instance(), nullptr, this, nullptr);
  return true;
}
void MeasPageWgt::onLeaveCancelled() {
  connect(&DeviceServer::instance(), &DeviceServer::signalAcqReceivedFromDevice,
          this, &MeasPageWgt::onSignalAcqReceived, Qt::UniqueConnection);
}
void MeasPageWgt::save() {
  QString error;
  if (!ItemEditSession::instance().commit(&error))
    QMessageBox::warning(this, tr("保存失败"), error);
}
void MeasPageWgt::giveUp() {
  ItemEditSession::instance().discard();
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
    this->setEnabled(false);
    return;
  }
  this->setEnabled(true);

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

  if (serialNumber !=
      ClientOnlineDlg::selectedClient().value_or(ClientInfo{}).serialNumber) {
    return;
  }

  if (compressed) {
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
    QMessageBox::warning(this, tr("采样失败"), error);
    emit changeEnable(true);
    return;
  }
  onSwitchRawData();

  m_runTimes++;
  if (m_runTimes == ui->sbxCount->value())
    emit changeEnable(true);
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
  m_resultModel = new QStandardItemModel(0, kResultColumnCount, this);
  m_statisModel = new QStandardItemModel(kResultColumnCount, 3, this);

  QStringList resultHeaders;
  for (int i = 0; i < kMaxDisplaySubItems; ++i)
    resultHeaders << QStringLiteral("--");
  for (int i = 0; i < kMaxUiPeaks; ++i)
    resultHeaders << EnumMappings::toText(static_cast<PeakType>(i));
  for (int i = 0; i < kMaxDisplaySubItems * 2; ++i)
    resultHeaders << QStringLiteral("--");
  m_resultModel->setHorizontalHeaderLabels(resultHeaders);
  m_statisModel->setVerticalHeaderLabels(resultHeaders);
  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});

  ui->tableViewStatis->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  for (int i = 0; i < m_dataModel->columnCount(); ++i)
    m_dataModel->setHeaderData(i, Qt::Horizontal, QString::number(i));
  ui->tableViewData->setModel(m_dataModel);
  ui->tableViewData->setToolTip(tr("未处理的原始采样信号。"));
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

  DoubleSpinBoxDelegate *delegate;
  ui->tableViewStatis->setItemDelegate(delegate = new DoubleSpinBoxDelegate(7));
  delegate->setRange(0, 65535);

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
MeasPageWgt::computeRawData(const QByteArray &rawData, int sampleIndex) {
  ComputedSignalRow row;
  row.resultCells.fill(kInvalidSignalResult, kResultColumnCount);
  const auto *item = ItemEditSession::instance().hasItem()
                         ? &ItemEditSession::instance().current()
                         : nullptr;
  if (!item) {
    row.analysis.error = "missing_item";
    return row;
  }
  setAnalyzerPeakInfoFromItem(m_signalAnalyzer, item);
  const auto bytes = rawData.mid(4);
  // Device SignalAcq.data_le and stored waveforms contain little-endian U16.
  // The analyzer's byte-stream overload uses a different explicit contract.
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
  if (sampleIndex < 0)
    sampleIndex = ui->listSampType->currentRow();
  const SampTypePo *sample = nullptr;
  if (sampleIndex >= 0 && sampleIndex < item->sampleTypes.size())
    sample = &item->sampleTypes[sampleIndex];
  for (int i = 0; i < std::min(kMaxDisplaySubItems, item->subItems.size());
       ++i) {
    const auto *sub = &item->subItems[i];
    const auto formula =
        sub ? m_signalAnalyzer.evaluateFormula(
                  PeakType(sub->p1), PeakType(sub->p2), PeakType(sub->p3),
                  FormulaType(sub->formulaType))
            : FormulaCalculation{};
    row.formulas.append(formula);
    row.resultCells[i] = formula.result;
    calibfit::result::Result result;
    QString conclusion = tr("无效信号");
    if (sub && sample && formula.error.empty() && row.analysis.complete &&
        std::isfinite(formula.result)) {
      const BindingPo *selected = nullptr;
      for (const auto &binding : item->bindings)
        if (binding.subItemId == sub->id &&
            binding.sampleTypeId == sample->id) {
          selected = &binding;
          break;
        }
      const auto *curve = selected && selected->curveId
                              ? findEntityById(item->curves, selected->curveId)
                              : nullptr;
      const auto *profile =
          selected && selected->rangeProfileId
              ? findEntityById(item->rangeProfiles, selected->rangeProfileId)
              : nullptr;
      calibfit::PcModelAdapter model;
      if (!curve || !curve->coefficients ||
          !model.create(calibfit::FittingAlgo(curve->method),
                        *curve->coefficients)) {
        result.status = calibfit::result::Status::InvalidCurve;
        conclusion = tr("未配置标曲");
      } else {
        model.setDomain(curve->lineMin, curve->lineMax);
        std::array<calibfit::result::Range, calibfit::ItemLimits::max_ranges>
            ranges{};
        const int count = profile ? profile->ranges.size() : 0;
        if (count > int(ranges.size())) {
          result.status = calibfit::result::Status::InvalidCurve;
        } else {
          for (int j = 0; j < count; ++j) {
            const auto &r = profile->ranges[j];
            ranges[j] = {r.minValue, r.maxValue, r.isNormal};
          }
          result = calibfit::result::evaluate(
              model, formula.result, curve->lineMin, curve->lineMax,
              count ? ranges.data() : nullptr, size_t(count));
          if (result.status == calibfit::result::Status::Valid &&
              result.matchedRange >= 0) {
            const auto &chosen = profile->ranges[result.matchedRange];
            conclusion = chosen.label.isEmpty()
                             ? (result.isNormal ? tr("正常") : tr("异常"))
                             : chosen.label;
          }
        }
        if (result.status == calibfit::result::Status::BelowMeasuringRange)
          conclusion = tr("低于测量范围");
        else if (result.status == calibfit::result::Status::AboveMeasuringRange)
          conclusion = tr("高于测量范围");
        else if (result.status == calibfit::result::Status::NotClassified)
          conclusion = tr("未命中参考范围");
        else if (result.status == calibfit::result::Status::InvalidCurve ||
                 result.status == calibfit::result::Status::InverseFailed)
          conclusion = tr("定标反解失败");
      }
    }
    row.concentrations.append(result);
    row.conclusions.append(conclusion);
    row.resultCells[kConcentrationOffset + i] =
        (result.status == calibfit::result::Status::Valid ||
         result.status == calibfit::result::Status::NotClassified)
            ? result.concentration
            : kInvalidSignalResult;
  }
  if (row.analysis.complete)
    for (int i = 0; i < kMaxUiPeaks; ++i)
      row.resultCells[kPeakResultOffset + i] =
          m_signalAnalyzer.peakResultBy(static_cast<PeakType>(i));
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
    auto *item = new QStandardItem();
    item->setData(std::isfinite(value) ? QVariant(value)
                                       : QVariant(QStringLiteral("N/A")),
                  Qt::EditRole);
    item->setData(QVariant::fromValue(recordId), Qt::UserRole);
    const int column = resultItems.size();
    item->setToolTip(SignalExport::number(value));
    if (column >= kConcentrationOffset && column < kInterpretationOffset) {
      const int sub = column - kConcentrationOffset;
      if (sub < computed.concentrations.size()) {
        const auto &result = computed.concentrations[sub];
        if (result.status == calibfit::result::Status::AboveMeasuringRange)
          item->setData(tr(">%1").arg(result.concentration, 0, 'g', 8),
                        Qt::EditRole);
        else if (result.status == calibfit::result::Status::BelowMeasuringRange)
          item->setData(tr("<%1").arg(result.concentration, 0, 'g', 8),
                        Qt::EditRole);
        item->setToolTip(computed.conclusions.value(sub));
      }
    } else if (column >= kInterpretationOffset) {
      item->setData(computed.conclusions.value(column - kInterpretationOffset),
                    Qt::EditRole);
      item->setToolTip(
          computed.conclusions.value(column - kInterpretationOffset));
    }
    if (column < computed.formulas.size() &&
        !computed.formulas[column].error.empty())
      item->setToolTip(QString::fromStdString(computed.formulas[column].error));
    else if (!computed.analysis.complete)
      item->setToolTip(QString::fromStdString(computed.analysis.error));
    resultItems.append(item);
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
    QMessageBox::warning(this, tr("警告"), tr("发送测量命令失败"));
    emit changeEnable(true);
  }
}

void MeasPageWgt::on_btnClearAll_clicked() {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return;
  if (QMessageBox::question(this, tr("删除数据"),
                            tr("你真的要删除当前表格的全部数据吗?")) !=
      QMessageBox::Yes)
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
  if (QMessageBox::question(this, tr("删除数据"),
                            tr("确定删除选中行的数据吗？")) != QMessageBox::Yes)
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
  if (QMessageBox::question(this, tr("删除数据"),
                            tr("你真的要删除项目的所有实验数据吗?")) !=
      QMessageBox::Yes)
    return;
  auto next = session.current();
  next.measurements.clear();
  QString error;
  if (!session.replaceWorking(std::move(next), &error))
    QMessageBox::warning(this, tr("删除失败"), error);
  onSwitchRawData();
}

void MeasPageWgt::on_btnCalcResult_clicked() {
  for (int col = 0; col < kResultColumnCount; ++col) {
    if (col >= kInterpretationOffset ||
        ui->tableViewResult->isColumnHidden(col))
      continue;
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
    int sampleIndex;
  };
  QVector<Group> groups;
  for (int i = 0; i < item->sampleTypes.size(); ++i) {
    const auto *sample = &item->sampleTypes[i];
    const auto name = sample
                          ? EnumMappings::toText(SampType(sample->sampleType))
                          : QStringLiteral("N/A");
    QMap<int, QVector<QByteArray>> solutions;
    for (const auto &raw : item->measurements) {
      if (raw.sampleTypeId != sample->id)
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
          {name + " (" + tr("溶液%1").arg(it.key() + 1) + ")", it.value(), i});
  }
  if (groups.isEmpty()) {
    if (errorMessage)
      *errorMessage = tr("当前没有数据可以导出");
    return false;
  }

  QStringList labels;
  QVector<int> columns;
  for (int i = 0; i < std::min(kMaxDisplaySubItems, item->subItems.size());
       ++i) {
    const auto *sub = &item->subItems[i];
    if (!sub)
      continue;
    labels << sub->name + ":" +
                  m_resultModel->headerData(i, Qt::Horizontal).toString();
    columns << i;
  }
  std::array<bool, kMaxPeaks> configured{};
  for (const auto &peak : item->peaks) {
    const int index = static_cast<int>(peak.peakType);
    if (index >= 0 && index < kMaxUiPeaks)
      configured[index] = true;
  }
  for (int i = 0; i < kMaxUiPeaks; ++i)
    if (configured[i]) {
      labels << tr("%1 信号值")
                    .arg(EnumMappings::toText(static_cast<PeakType>(i)));
      columns << kPeakResultOffset + i;
    }
  for (int i = 0; i < std::min(kMaxDisplaySubItems, item->subItems.size());
       ++i) {
    labels << item->subItems[i].name + ":" + tr("浓度");
    columns << kConcentrationOffset + i;
  }
  const auto statisticsLabels = labels;
  for (int i = 0; i < kMaxUiPeaks; ++i)
    if (configured[i])
      labels << tr("%1 原始峰高")
                    .arg(EnumMappings::toText(static_cast<PeakType>(i)));

  return SignalExport::save(
      filePath,
      [&](QTextStream &stream) {
        for (const auto &group : groups) {
          SignalExport::row(stream, {group.name});
          QVector<SignalAnalysis> analyses;
          SignalExport::Rows results;
          QVector<QStringList> displayResults;
          for (const auto &raw : group.data) {
            auto computed = computeRawData(raw, group.sampleIndex);
            QVector<double> values;
            for (int column : columns)
              values << computed.resultCells[column];
            for (int i = 0; i < kMaxUiPeaks; ++i)
              if (configured[i]) {
                const auto &peaks = computed.analysis.peaks;
                const auto peak = std::find_if(
                    peaks.begin(), peaks.end(), [i](const PeakAnalysis &p) {
                      return static_cast<int>(p.config.type) == i &&
                             p.calculated;
                    });
                values << (peak == peaks.end() ? kInvalidSignalResult
                                               : peak->peakRaw);
              }
            QStringList display;
            for (int column = 0; column < values.size(); ++column) {
              QString text = SignalExport::number(values[column]);
              if (column < columns.size() &&
                  columns[column] >= kConcentrationOffset &&
                  columns[column] < kInterpretationOffset) {
                const auto &concentration =
                    computed
                        .concentrations[columns[column] - kConcentrationOffset];
                if (concentration.status ==
                    calibfit::result::Status::AboveMeasuringRange)
                  text =
                      ">" + SignalExport::number(concentration.concentration);
                if (concentration.status ==
                    calibfit::result::Status::BelowMeasuringRange)
                  text =
                      "<" + SignalExport::number(concentration.concentration);
              }
              display << text;
            }
            display += computed.conclusions;
            displayResults.append(std::move(display));
            results.append(std::move(values));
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
          SignalExport::row(stream, {tr("计算结果")});
          QStringList displayLabels = QStringList{tr("测次")} + labels;
          for (int i = 0;
               i < std::min(kMaxDisplaySubItems, item->subItems.size()); ++i)
            displayLabels << item->subItems[i].name + ":" + tr("结论");
          SignalExport::row(stream, displayLabels);
          for (int i = 0; i < displayResults.size(); ++i)
            SignalExport::row(stream, QStringList{QString::number(i + 1)} +
                                          displayResults[i]);
          SignalExport::row(stream, {});
          SignalExport::statisticsTable(stream, statisticsLabels, results);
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
  if (!exportData(path, &error))
    QMessageBox::warning(this, tr("导出失败"), error);
}
