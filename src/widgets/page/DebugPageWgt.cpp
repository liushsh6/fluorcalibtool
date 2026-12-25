#include "edition.hpp"
#include "DebugPageWgt.h"

#include <QDateTime>
#include <QDir>
#include <QDebug>
#include <QFileDialog>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QAbstractButton>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QSignalBlocker>
#include <algorithm>
#include <array>
#include <cmath>

#include "database/item/ItemValidation.h"
#include "database/calibfit/fluor/SignalSamples.hpp"
#include "database/show/EnumMappings.h"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "middle/service/SignalExport.h"
#include "public/network/DeviceServer.h"
#include "settings/DbgCfg.h"
#include "ui_DebugPageWgt.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/widget/delegate/ComboBoxDelegate.h"
#include "widgets/widget/delegate/DoubleSpinBoxDelegate.h"
#include "widgets/widget/delegate/SpinBoxDelegate.h"

namespace {
constexpr int kMaxUiPeaks = static_cast<int>(kMaxPeaks);
constexpr size_t kMaxRawBytes = 2560; // 安全上限（与设备协议保持一致）

QList<QStandardItem *> formulaRow(int type, int p1, int p2, int p3) {
  auto item = [](int value) {
    auto *cell = new QStandardItem;
    cell->setData(value, Qt::EditRole);
    return cell;
  };
  return {item(type), item(p1), item(p2), item(p3)};
}

QList<QStandardItem *> defaultFormulaRow() {
  return formulaRow(int(FormulaType::P1OverP2), int(PeakType::PT_T1),
                    int(PeakType::PT_C), int(PeakType::PT_T2));
}

} // namespace

DebugPageWgt::DebugPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::DebugPageWgt) {
  ui->setupUi(this);
  {
    QSignalBlocker blocker(ui->cbbCalcType);
    for (const auto &entry : EnumMappings::allPeakAlgor())
      ui->cbbCalcType->addItem(entry.second, entry.first);
    ui->cbbCalcType->setCurrentIndex(
        ui->cbbCalcType->findData(int(PeakAlgor::PCM_HighestPeakArea)));
  }
  initPeak();
  initModel();
  initFormula();
#if FLUORCALIBTOOL_LITE
  ui->btnAsNewReagent->hide();
  ui->btnAsNewReagent->setEnabled(false);
#endif
}

DebugPageWgt::~DebugPageWgt() { delete ui; }

void DebugPageWgt::applyTheme(ThemeMode theme) {
  IPageWidget::applyTheme(theme);
  if (ui && ui->chartWgt)
    ui->chartWgt->applyTheme(theme);
}

void DebugPageWgt::onEnter(EPageModel) {
  connect(&DeviceServer::instance(), &DeviceServer::signalAcqReceivedFromDevice,
          this, &DebugPageWgt::onSignalAcqReceivedFromDevice,
          Qt::UniqueConnection);

  loadConfig();

  setAnalyzerPeakInfo();
  ui->chartWgt->setPeakVect(m_peakVect);
  applyPeakRangesToRawView();
}

bool DebugPageWgt::onLeave(EPageModel) {
  disconnect(&DeviceServer::instance(), nullptr, this, nullptr);
  saveConfig();
  return true;
}

bool DebugPageWgt::save() {
  saveConfig();
  return IPageWidget::save();
}

bool DebugPageWgt::confirmCloseWithCachedData() {
  if (m_deviceDataBySerial.isEmpty())
    return true;

  QMessageBox confirmation(QMessageBox::Question, tr("提示"),
                           tr("退出后数据不再保留，是否确定退出？"),
                           QMessageBox::Yes | QMessageBox::No, this);
  confirmation.button(QMessageBox::Yes)->setText(tr("退出"));
  confirmation.button(QMessageBox::No)->setText(tr("继续使用"));
  confirmation.setDefaultButton(QMessageBox::No);
  confirmation.setEscapeButton(QMessageBox::No);
  return confirmation.exec() == QMessageBox::Yes;
}

void DebugPageWgt::loadConfig() {
  DbgCfg cfg;
  cfg::App::instance().read(cfg);

  // 1) 清空旧状态
  m_peakVect.clear();

  // 写表格不触发 itemChanged
  QSignalBlocker bk(m_peakModel);

  // 2) 峰窗口装载：数量限定 2~6
  const int n1 = int(cfg.m_pos1Vect.size());
  const int n2 = int(cfg.m_pos2Vect.size());
  const int n3 = int(cfg.m_numberVect.size());
  const bool lenOk = (n1 == n2) && (n2 == n3);
  int peakCount = lenOk ? n1 : 0;
  if (peakCount < 2 || peakCount > kMaxUiPeaks)
    peakCount = 0;

  if (peakCount == 0) {
    peakCount = 4; // 保留原缺省4段，不自动升级为四联
    for (int i = 0; i < peakCount; ++i) {
      PeakPo p;
      p.startPos = i * 150;
      p.endPos = i * 150 + 150;
      p.number = 20;
      p.peakType = qint64(static_cast<PeakType>(i));
      m_peakVect.append(p);
    }
  } else {
    for (int i = 0; i < peakCount; ++i) {
      PeakPo p;
      p.startPos = cfg.m_pos1Vect[i];
      p.endPos = cfg.m_pos2Vect[i];
      p.number = cfg.m_numberVect[i];
      p.peakType = qint64(static_cast<PeakType>(i));
      m_peakVect.append(p);
    }
  }

  // 3) UI 可见行 + 下拉
  ui->cbbPeak->setCurrentIndex(peakCount - 2);
  for (int i = 0; i < kMaxUiPeaks; ++i)
    ui->tableViewPeak->setRowHidden(i, i >= peakCount);
  // 4) 回灌表格（EditRole）
  for (int i = 0; i < peakCount; ++i) {
    m_peakModel->setData(m_peakModel->index(i, 0), m_peakVect[i].startPos,
                         Qt::EditRole);
    m_peakModel->setData(m_peakModel->index(i, 1), m_peakVect[i].endPos,
                         Qt::EditRole);
    m_peakModel->setData(m_peakModel->index(i, 2), m_peakVect[i].number,
                         Qt::EditRole);
  }

  int requiredPointCount =
      std::max(ui->sbxPointCount->minimum(), cfg.m_pointCount);
  for (const PeakPo &peak : m_peakVect) {
    requiredPointCount =
        std::max(requiredPointCount,
                 static_cast<int>(std::max(peak.startPos, peak.endPos)));
  }
  requiredPointCount =
      std::min(requiredPointCount, ui->sbxPointCount->maximum());
  {
    QSignalBlocker pointCountBlocker(ui->sbxPointCount);
    ui->sbxPointCount->setValue(requiredPointCount);
  }
  m_pointCount = ui->sbxPointCount->value();
  if (m_peakDelegate)
    m_peakDelegate->setMaximum(m_pointCount);
  ui->chartWgt->setPointCount(m_pointCount);

  // 5) 算法
  const int savedMethod = ui->cbbCalcType->findData(int(cfg.m_peakAlgor));
  const int defaultMethod =
      ui->cbbCalcType->findData(int(PeakAlgor::PCM_HighestPeakArea));
  ui->cbbCalcType->setCurrentIndex(savedMethod >= 0 ? savedMethod
                                                    : defaultMethod);

  // 6) 公式表装载
  {
    m_loadingFormula = true; // 加载配置时不触发联动逻辑
    m_formulaModel->removeRows(0, m_formulaModel->rowCount());

    if (cfg.m_formulaTypeVect.size() == cfg.m_formulaP1Vect.size() &&
        cfg.m_formulaP1Vect.size() == cfg.m_formulaP2Vect.size() &&
        cfg.m_formulaP2Vect.size() == cfg.m_formulaP3Vect.size() &&
        !cfg.m_formulaTypeVect.empty()) {
      int formulaCount = static_cast<int>(cfg.m_formulaTypeVect.size());
      formulaCount = std::max(1, std::min(16, formulaCount));

      for (int i = 0; i < formulaCount; ++i)
        m_formulaModel->appendRow(
            formulaRow(cfg.m_formulaTypeVect[i], cfg.m_formulaP1Vect[i],
                       cfg.m_formulaP2Vect[i], cfg.m_formulaP3Vect[i]));
    }

    // An empty configuration is restored by ensureFormulaRowConstraints().

    m_loadingFormula = false;
  } // <<< 加载完毕，恢复公式联动

  ensureFormulaRowConstraints();
  syncModelsToFormula();
  ui->tableViewFormula->selectRow(0);
  updateFormulaRowActions();
  setAnalyzerPeakInfo();
  ui->chartWgt->setPeakVect(m_peakVect);
}

void DebugPageWgt::saveConfig() {
  DbgCfg cfg = cfg::App::instance().read<DbgCfg>();
  cfg.m_pointCount = ui->sbxPointCount->value();
  cfg.m_peakAlgor =
      static_cast<PeakAlgor>(ui->cbbCalcType->currentData().toInt());

  // 峰值参数：以组合框为准
  const int count = ui->cbbPeak->currentIndex() + 2;
  cfg.m_pos1Vect.clear();
  cfg.m_pos2Vect.clear();
  cfg.m_numberVect.clear();
  for (int i = 0; i < count && i < m_peakVect.size(); ++i) {
    cfg.m_pos1Vect.push_back(m_peakVect[i].startPos);
    cfg.m_pos2Vect.push_back(m_peakVect[i].endPos);
    cfg.m_numberVect.push_back(m_peakVect[i].number);
  }

  // 公式参数
  cfg.m_formulaTypeVect.clear();
  cfg.m_formulaP1Vect.clear();
  cfg.m_formulaP2Vect.clear();
  cfg.m_formulaP3Vect.clear();
  const int rows = std::max(1, std::min(16, m_formulaModel->rowCount()));
  for (int r = 0; r < rows; ++r) {
    cfg.m_formulaTypeVect.push_back(
        uint8_t(m_formulaModel->index(r, 0).data(Qt::EditRole).toInt()));
    cfg.m_formulaP1Vect.push_back(
        uint8_t(m_formulaModel->index(r, 1).data(Qt::EditRole).toInt()));
    cfg.m_formulaP2Vect.push_back(
        uint8_t(m_formulaModel->index(r, 2).data(Qt::EditRole).toInt()));
    cfg.m_formulaP3Vect.push_back(
        uint8_t(m_formulaModel->index(r, 3).data(Qt::EditRole).toInt()));
  }

  cfg::App::instance().write(cfg);
}

void DebugPageWgt::previewPeakRange(int index, int start, int end) {
  auto preview = m_peakVect;
  if (index >= 0 && index < preview.size()) {
    preview[index].startPos = start;
    preview[index].endPos = end;
  }
  ui->chartWgt->setPeakVect(preview);
}

bool DebugPageWgt::setPeakRange(int index, int start, int end) {
  if (index < 0 || index >= m_peakVect.size() || start < 0 || start >= end ||
      end > m_pointCount) {
    ui->chartWgt->setPeakVect(m_peakVect);
    return false;
  }
  auto candidate = makeDefaultItemPo();
  candidate.collectingPoints = m_pointCount;
  candidate.peaks = m_peakVect;
  candidate.peaks[index].startPos = start;
  candidate.peaks[index].endPos = end;
  if (!validateItem(candidate)) {
    ui->chartWgt->setPeakVect(m_peakVect);
    return false;
  }
  auto &peak = m_peakVect[index];
  if (peak.startPos == start && peak.endPos == end) {
    ui->chartWgt->setPeakVect(m_peakVect);
    return true;
  }
  peak.startPos = start;
  peak.endPos = end;
  {
    // Notify QTableView of the changes; only suppress the feedback handler.
    QScopedValueRollback<bool> syncing(m_syncingPeakModel, true);
    m_peakModel->setData(m_peakModel->index(index, 0), start, Qt::EditRole);
    m_peakModel->setData(m_peakModel->index(index, 1), end, Qt::EditRole);
  }
  setAnalyzerPeakInfo();
  ui->chartWgt->setPeakVect(m_peakVect);
  rebuildCurrentDeviceView();
  emit peakRangesChanged();
  return true;
}

void DebugPageWgt::onPeakItemChanged(QStandardItem *item) {
  if (m_syncingPeakModel || !item)
    return;
  const int row = item->row();
  if (row < 0 || row >= m_peakVect.size())
    return;

  auto candidate = makeDefaultItemPo();
  candidate.collectingPoints = m_pointCount;
  candidate.peaks = m_peakVect;
  auto &peak = candidate.peaks[row];
  const int column = item->column();
  if (column == 0)
    peak.startPos = item->data(Qt::EditRole).toInt();
  else if (column == 1)
    peak.endPos = item->data(Qt::EditRole).toInt();
  else if (column == 2)
    peak.number = item->data(Qt::EditRole).toInt();
  else
    return;
  const auto validation = validateItem(candidate);
  if (!validation) {
    const auto &old = m_peakVect[row];
    QScopedValueRollback<bool> syncing(m_syncingPeakModel, true);
    item->setData(column == 0   ? old.startPos
                  : column == 1 ? old.endPos
                                : old.number,
                  Qt::EditRole);
    emit readyMessage(validation.message());
    return;
  }
  m_peakVect = std::move(candidate.peaks);
  setAnalyzerPeakInfo();
  ui->chartWgt->setPeakVect(m_peakVect);
  rebuildCurrentDeviceView();
  emit peakRangesChanged();
}

void DebugPageWgt::onPointCountChanged(int pointCount) {
  if (pointCount == m_pointCount)
    return;

  if (hasPeakRangeOutsidePointCount(pointCount)) {
    QSignalBlocker blocker(ui->sbxPointCount);
    ui->sbxPointCount->setValue(m_pointCount);
    QMessageBox::warning(this, tr("警告"),
                         tr("峰值区间超出采样点数，无法修改采样点数！"));
    return;
  }

  m_pointCount = pointCount;
  if (m_peakDelegate)
    m_peakDelegate->setMaximum(pointCount);
  ui->chartWgt->setPointCount(pointCount);
  emit peakRangesChanged();
}

void DebugPageWgt::updateSelection() {
  const auto rows = ui->tableViewData->selectionModel()->selectedRows();
  ui->chartWgt->setCurrentRow(rows.isEmpty() ? -1 : rows.first().row());
  ui->btnDelRows->setEnabled(!rows.isEmpty());
}

void DebugPageWgt::onSignalAcqReceivedFromDevice(QByteArray data,
                                                 uint32_t sampleCount,
                                                 bool compressed,
                                                 QString serialNumber) {

  if (compressed) {
    DeviceServer::instance().cancelAcquisition(serialNumber);
    qWarning() << "Device calibration rejected compressed acquisition";
    QMessageBox::warning(this, tr("警告"), tr("暂不支持压缩采样数据"));
    return;
  }

  const uint32_t requestedPointCount = static_cast<uint32_t>(m_pointCount);
  const quint64 expectedByteCount =
      static_cast<quint64>(requestedPointCount) * sizeof(uint16_t);
  if (sampleCount != requestedPointCount ||
      static_cast<quint64>(data.size()) != expectedByteCount) {
    DeviceServer::instance().cancelAcquisition(serialNumber);
    qWarning() << "Device calibration signal size mismatch, expected:"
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
    return;
  }

  std::vector<uint16_t> rawSignal;
  QString errorMessage;
  if (!decodeRawSignal(data, sampleCount, rawSignal, errorMessage)) {
    DeviceServer::instance().cancelAcquisition(serialNumber);
    qWarning() << "Device calibration signal decoding failed:" << errorMessage;
    QMessageBox::warning(this, tr("警告"), errorMessage);
    return;
  }

  ComputedSignalRow computedRow;
  if (!computeSignalRow(rawSignal, computedRow, &errorMessage)) {
    DeviceServer::instance().cancelAcquisition(serialNumber);
    qWarning() << "Device calibration signal analysis failed:" << errorMessage;
    QMessageBox::warning(this, tr("警告"), errorMessage);
    return;
  }

  DeviceRawData &deviceData = m_deviceDataBySerial[serialNumber];
  if (const auto client = ClientOnlineDlg::clientBySerialNumber(serialNumber)) {
    deviceData.client = *client;
  } else {
    deviceData.client.serialNumber = serialNumber;
  }
  const qint64 key = m_nextScanKey++;
  deviceData.rawSignals.append({key, std::move(rawSignal)});

  const QString selectedSerial = ui->cbbDevice->currentData().toString();
  refreshDeviceCombo(selectedSerial.isEmpty() ? serialNumber : selectedSerial);

  if (ui->cbbDevice->currentData().toString() == serialNumber) {
    m_displayedSerial = serialNumber;
    appendComputedRowToView(computedRow, key);
    recomputeStatistics();
  }
}

bool DebugPageWgt::decodeRawSignal(const QByteArray &data, uint32_t sampleCount,
                                   std::vector<uint16_t> &rawSignal,
                                   QString &errorMessage) const {
  if (!fluor_signal::decodeLittleEndian(
          reinterpret_cast<const uint8_t *>(data.constData()),
          size_t(data.size()), sampleCount, kMaxRawBytes / 2, rawSignal)) {
    errorMessage = tr("数据长度异常");
    return false;
  }
  return true;
}

bool DebugPageWgt::computeSignalRow(const std::vector<uint16_t> &raw,
                                    ComputedSignalRow &row,
                                    QString *errorMessage) {
  row = ComputedSignalRow{};
  setAnalyzerPeakInfo();
  m_analyzer.analyze(
      raw.data(), raw.size(),
      static_cast<PeakAlgor>(ui->cbbCalcType->currentData().toInt()));
  row.analysis = m_analyzer.analysis();
  // User formulas come first, followed by the configured peaks' calculated
  // signals and then their baseline levels.
  for (const auto &fc : currentFormulaList()) {
    const auto calculation =
        m_analyzer.evaluateFormula(fc.p1, fc.p2, fc.p3, fc.type);
    row.formulas.append(calculation);
    row.resultCells << calculation.result;
  }
  // Display each configured peak's algorithm result, followed by its baseline.
  QVector<double> baselineValues;
  baselineValues.reserve(m_peakVect.size());
  for (const auto &configuredPeak : m_peakVect) {
    const PeakType type = static_cast<PeakType>(configuredPeak.peakType);
    const auto peak =
        std::find_if(row.analysis.peaks.cbegin(), row.analysis.peaks.cend(),
                     [type](const PeakAnalysis &value) {
                       return value.config.type == type && value.calculated;
                     });
    if (peak == row.analysis.peaks.cend()) {
      row.resultCells << kInvalidSignalResult;
      baselineValues << 0.0;
      continue;
    }
    row.resultCells << peak->result;
    baselineValues << static_cast<double>(peak->baseline);
  }
  row.resultCells += baselineValues;
  if (errorMessage)
    *errorMessage = QString::fromStdString(row.analysis.error);
  return !raw.empty();
}

MeasurementTableModel::Row
DebugPageWgt::tableRow(const ComputedSignalRow &computed, qint64 key) const {
  MeasurementTableModel::Row row;
  row.key = row.recordId = key;
  for (uint16_t value : computed.analysis.raw)
    row.raw.append(int(value));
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
  return row;
}

void DebugPageWgt::appendComputedRowToView(const ComputedSignalRow &row,
                                           qint64 key) {
  m_measurementModel->appendRow(tableRow(row, key));
  applyPeakRangesToRawView();
  ui->chartWgt->appendRawData(row.analysis);
}

void DebugPageWgt::refreshDeviceCombo(const QString &preferredSerial) {
  const QString selected = preferredSerial.isEmpty()
                               ? ui->cbbDevice->currentData().toString()
                               : preferredSerial;

  QSignalBlocker blocker(ui->cbbDevice);
  ui->cbbDevice->clear();

  for (auto it = m_deviceDataBySerial.cbegin();
       it != m_deviceDataBySerial.cend(); ++it) {
    ui->cbbDevice->addItem(it.key(), it.key());
  }

  int index = selected.isEmpty() ? -1 : ui->cbbDevice->findData(selected);
  if (index < 0 && ui->cbbDevice->count() > 0)
    index = 0;
  ui->cbbDevice->setCurrentIndex(index);
}

void DebugPageWgt::rebuildCurrentDeviceView() {
  const QString serial = ui->cbbDevice->currentData().toString();
  const auto device = m_deviceDataBySerial.constFind(serial);
  const int count =
      device == m_deviceDataBySerial.cend() ? 0 : device->rawSignals.size();
  bool sameRows =
      serial == m_displayedSerial && count == m_measurementModel->rowCount();
  if (sameRows && device != m_deviceDataBySerial.cend())
    for (int row = 0; row < count; ++row)
      sameRows = sameRows &&
                 m_measurementModel->rowKey(row) == device->rawSignals[row].key;
  if (!sameRows) {
    m_measurementModel->clear();
    ui->chartWgt->removeAllRawData();
  }
  m_displayedSerial = serial;
  QVector<SignalAnalysis> analyses;
  for (int row = 0; row < count; ++row) {
    const auto &scan = device->rawSignals[row];
    ComputedSignalRow computed;
    computeSignalRow(scan.samples, computed);
    if (sameRows) {
      auto values = tableRow(computed, scan.key);
      m_measurementModel->replaceResults(row, std::move(values.results),
                                         std::move(values.tooltips));
      analyses.append(std::move(computed.analysis));
    } else {
      appendComputedRowToView(computed, scan.key);
    }
  }
  if (sameRows)
    ui->chartWgt->replaceRawData(analyses);
  applyPeakRangesToRawView();
  recomputeStatistics();
  updateSelection();
}

bool DebugPageWgt::writeDeviceCsv(const QString &filePath,
                                  const DeviceRawData &deviceData,
                                  QString *errorMessage) {
  if (deviceData.rawSignals.isEmpty()) {
    if (errorMessage)
      *errorMessage = tr("当前没有数据可以导出！");
    return false;
  }
  // CSV uses the same column order as the result table.
  const QStringList labels = m_measurementModel->resultHeaders();
  const int formulaCount = currentFormulaList().size();
  QVector<SignalAnalysis> analyses;
  SignalExport::Rows results;
  for (const auto &raw : deviceData.rawSignals) {
    ComputedSignalRow computed;
    computeSignalRow(raw.samples, computed);
    results.append(std::move(computed.resultCells));
    analyses.append(std::move(computed.analysis));
  }
  return SignalExport::save(
      filePath,
      [&](QTextStream &stream) {
        SignalExport::signalTable(stream, tr("原始数据"), analyses);
        SignalExport::algorithmTable(stream, analyses);
        SignalExport::peakTraceTable(stream, analyses);
        SignalExport::results(stream, tr("结果"), labels, results);
        SignalExport::statisticsTable(stream, labels.mid(0, formulaCount),
                                      results);
      },
      errorMessage);
}

void DebugPageWgt::initModel() {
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
      tr("信号列为所选0至13号算法的结果；各算法按自身规则处理本底。"));
  ui->tableViewResult->setItemDelegate(
      new DoubleSpinBoxDelegate(7, ui->tableViewResult));
  ui->tableViewStatis->setItemDelegate(
      new DoubleSpinBoxDelegate(7, ui->tableViewStatis));
  connect(ui->tableViewData->selectionModel(),
          &QItemSelectionModel::selectionChanged, this,
          &DebugPageWgt::updateSelection);
  connect(m_measurementModel, &QAbstractItemModel::columnsInserted, this,
          [this] { applyPeakRangesToRawView(); });
  connect(m_measurementModel, &QAbstractItemModel::columnsRemoved, this,
          [this] { applyPeakRangesToRawView(); });
  updateSelection();
}

void DebugPageWgt::initFormula() {
  m_formulaModel = new QStandardItemModel(0, 4, this);
  m_formulaModel->setHorizontalHeaderLabels({tr("公式"), "P1", "P2", "P3"});
  ui->tableViewFormula->setModel(m_formulaModel);
  ui->tableViewFormula->setSelectionMode(QAbstractItemView::SingleSelection);
  ui->tableViewFormula->setSelectionBehavior(QAbstractItemView::SelectRows);
  connect(ui->tableViewFormula->selectionModel(),
          &QItemSelectionModel::selectionChanged, this,
          [this] { updateFormulaRowActions(); });
  ui->tableViewFormula->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  // 公式类型下拉
  QMap<QVariant, QString> fMap;
  fMap[int(FormulaType::P1OverP2)] = "P1/P2";
  fMap[int(FormulaType::P1Only)] = "P1";
  fMap[int(FormulaType::P1PlusP2)] = "P1+P2";
  fMap[int(FormulaType::P1PlusP2PlusP3)] = "P1+P2+P3";
  fMap[int(FormulaType::P1PlusP2OverP3)] = "(P1+P2)/P3";
  fMap[int(FormulaType::P1OverP1PlusP2PlusP3)] = "P1/(P1+P2+P3)";
  fMap[int(FormulaType::P1OverP1PlusP2)] = "P1/(P1+P2)";
  fMap[int(FormulaType::P1OverP2PlusP3)] = "P1/(P2+P3)";
  fMap[int(FormulaType::P1OverP2OverP3)] = "P1/P2/P3";
  ui->tableViewFormula->setItemDelegateForColumn(
      0, new ComboBoxDelegate(fMap, this));

  // P1/P2/P3 下拉使用统一峰值枚举。
  QMap<QVariant, QString> pMap;
  for (const auto &entry : EnumMappings::allPeakType())
    pMap.insert(entry.first, entry.second);
  auto *pDel = new ComboBoxDelegate(pMap, this);
  ui->tableViewFormula->setItemDelegateForColumn(1, pDel);
  ui->tableViewFormula->setItemDelegateForColumn(2, pDel);
  ui->tableViewFormula->setItemDelegateForColumn(3, pDel);

  auto *hh = ui->tableViewFormula->horizontalHeader();
  hh->setStretchLastSection(false);
  hh->setSectionResizeMode(0, QHeaderView::Stretch);
  hh->setSectionResizeMode(1, QHeaderView::Fixed);
  hh->setSectionResizeMode(2, QHeaderView::Fixed);
  hh->setSectionResizeMode(3, QHeaderView::Fixed);

  const int base = ui->tableViewFormula->fontMetrics().horizontalAdvance(
                       QStringLiteral("X88")) +
                   12;
  const int w = base + 8;
  for (int c = 1; c <= 3; ++c)
    ui->tableViewFormula->setColumnWidth(c, w);

  // 变更联动
  connect(m_formulaModel, &QStandardItemModel::itemChanged, this,
          &DebugPageWgt::onFormulaItemChanged, Qt::UniqueConnection);
  connect(m_formulaModel, &QStandardItemModel::rowsInserted, this,
          &DebugPageWgt::onFormulaRowsChanged, Qt::UniqueConnection);
  connect(m_formulaModel, &QStandardItemModel::rowsRemoved, this,
          &DebugPageWgt::onFormulaRowsChanged, Qt::UniqueConnection);

  ensureFormulaRowConstraints();
  syncModelsToFormula();
  ui->tableViewFormula->selectRow(0);
  updateFormulaRowActions();
}

void DebugPageWgt::on_btnTest_clicked() {
  const auto client = ClientOnlineDlg::selectedClient();
  if (!client) {
    QMessageBox::warning(this, tr("警告"), tr("正在等待仪器主动连接..."));
    return;
  }

  if (!DeviceServer::instance().sendSignalAcq(
          client->ip, static_cast<uint32_t>(ui->sbxPointCount->value()),
          static_cast<uint32_t>(ui->sbxCount->value()),
          static_cast<uint32_t>(ui->sbxInterval->value() * 1000))) {
    qWarning() << "Device calibration command could not be sent";
    QMessageBox::warning(this, tr("警告"), tr("发送测量命令失败"));
  }
}

void DebugPageWgt::initPeak() {
  m_peakModel = new QStandardItemModel(kMaxUiPeaks, 3, this);
  for (int i = 0; i < kMaxUiPeaks; ++i) {
    m_peakModel->setHeaderData(i, Qt::Vertical,
                               EnumMappings::toText(static_cast<PeakType>(i)));
    m_peakModel->setHeaderData(i, Qt::Vertical, i, Qt::UserRole);
  }

  m_peakModel->setHeaderData(0, Qt::Horizontal, tr("起点"));
  m_peakModel->setHeaderData(1, Qt::Horizontal, tr("终点"));
  m_peakModel->setHeaderData(2, Qt::Horizontal, tr("取值"));

  ui->tableViewPeak->setModel(m_peakModel);
  m_pointCount = ui->sbxPointCount->value();
  m_peakDelegate = new SpinBoxDelegate(ui->tableViewPeak);
  m_peakDelegate->setMaximum(m_pointCount);
  ui->tableViewPeak->setItemDelegate(m_peakDelegate);
  ui->tableViewPeak->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  ui->chartWgt->setPointCount(m_pointCount);

  // evenFill(ui->tableViewPeak);

  connect(m_peakModel, &QStandardItemModel::itemChanged, this,
          &DebugPageWgt::onPeakItemChanged, Qt::UniqueConnection);
  connect(ui->sbxPointCount, qOverload<int>(&QSpinBox::valueChanged), this,
          &DebugPageWgt::onPointCountChanged, Qt::UniqueConnection);
}

void DebugPageWgt::on_cbbDevice_currentIndexChanged(int index) {
  Q_UNUSED(index)
  rebuildCurrentDeviceView();
}

void DebugPageWgt::on_cbbPeak_currentIndexChanged(int index) {
  const int newCount = qBound(2, index + 2, kMaxUiPeaks);
  const int oldCount = m_peakVect.size();

  if (newCount > oldCount) {
    for (int i = oldCount; i < newCount; ++i) {
      PeakPo p;
      p.peakType = qint64(static_cast<PeakType>(i));
      p.number = 20;
      ui->tableViewPeak->setRowHidden(m_peakVect.size(), false);
      m_peakModel->setData(m_peakModel->index(i, 0), p.startPos, Qt::EditRole);
      m_peakModel->setData(m_peakModel->index(i, 1), p.endPos, Qt::EditRole);
      m_peakModel->setData(m_peakModel->index(i, 2), p.number, Qt::EditRole);
      m_peakVect.append(p);
    }
  } else if (newCount < oldCount) {
    for (int i = oldCount - 1; i >= newCount; --i) {
      m_peakVect.removeLast();
      ui->tableViewPeak->setRowHidden(m_peakVect.size(), true);
    }
  }

  setAnalyzerPeakInfo();
  ui->chartWgt->setPeakVect(m_peakVect);
  syncModelsToFormula();
  rebuildCurrentDeviceView();
  emit peakRangesChanged();
}

void DebugPageWgt::on_btnCalcResult_clicked() { recomputeStatistics(); }

void DebugPageWgt::on_btnAsNewReagent_clicked() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  const auto formulas = currentFormulaList();
  if (formulas.size() > kMaxSubItems) {
    QMessageBox::warning(
        this, tr("提示"),
        tr("新试剂最多支持 %1 个检测项目，请将公式调整到 %1 个以内。")
            .arg(kMaxSubItems));
    return;
  }

  for (const auto &peak : m_peakVect) {
    if (peak.startPos >= peak.endPos || peak.endPos > m_pointCount ||
        peak.number <= 0) {
      QMessageBox::warning(this, tr("提示"),
                           tr("请检查峰值区间和取值数量：终点必须大于起点，区间"
                              "不能超出采样点数，取值数量必须大于 0。"));
      return;
    }
  }

  for (int row = 0; row < formulas.size(); ++row) {
    const auto &formula = formulas[row];
    int usedParameters = 3;
    switch (formula.type) {
    case FormulaType::P1Only:
      usedParameters = 1;
      break;
    case FormulaType::P1OverP2:
    case FormulaType::P1PlusP2:
    case FormulaType::P1OverP1PlusP2:
      usedParameters = 2;
      break;
    default:
      break;
    }
    const std::array<PeakType, 3> parameters{
        {formula.p1, formula.p2, formula.p3}};
    bool valid = formula.type < FormulaType::Count;
    for (int i = 0; i < usedParameters && valid; ++i)
      valid = std::any_of(m_peakVect.cbegin(), m_peakVect.cend(),
                          [&](const PeakPo &peak) {
                            return peak.peakType == qint64(parameters[i]);
                          });
    if (!valid) {
      QMessageBox::warning(
          this, tr("提示"),
          tr("第 %1 个公式使用了当前检测卡未配置的峰，请先调整公式。")
              .arg(row + 1));
      return;
    }
  }

  if (ItemEditSession::instance().isDirty()) {
    QMessageBox::warning(this, tr("未保存修改"),
                         tr("请先保存或放弃当前试剂的修改。"));
    return;
  }
  NewItemDlg dialog(this);
  dialog.setWindowTitle(tr("作为新试剂"));
  dialog.setFixedCollectingPoints(m_pointCount);
  if (dialog.exec() != QDialog::Accepted)
    return;

  auto document = dialog.document(formulas.size());
  document.peakAlgor = ui->cbbCalcType->currentData().toLongLong();
  document.peaks = m_peakVect;
  for (int i = 0; i < formulas.size(); ++i) {
    const auto &formula = formulas[i];
    auto &sub = document.subItems[i];
    sub.formulaType = qint64(formula.type);
    sub.p1 = qint64(formula.p1);
    sub.p2 = qint64(formula.p2);
    sub.p3 = qint64(formula.p3);
  }
  SaveResult saved;
  QString errorMessage;
  if (!ItemRepository::instance().save({}, document, saved, &errorMessage)) {
    QMessageBox::warning(this, tr("保存失败"),
                         tr("新试剂保存失败：%1").arg(errorMessage));
    return;
  }
  emit reagentCreated(saved.document.id);
}

void DebugPageWgt::recomputeStatistics() {
  const auto formulas = currentFormulaList();
  m_statisModel->setRowCount(formulas.size());
  for (int i = 0; i < formulas.size(); ++i) {
    m_statisModel->setHeaderData(i, Qt::Vertical,
                                 formulaExprMapped(formulas[i]));
    std::vector<double> values;
    for (int row = 0; row < m_measurementModel->rowCount(); ++row) {
      bool ok = false;
      const double value =
          m_measurementModel->resultValue(row, i).toDouble(&ok);
      values.push_back(ok ? value : kInvalidSignalResult);
    }
    const auto stats = SignalExport::statistics(values);
    const std::array<double, 3> metrics{
        {stats.mean, stats.standardDeviation, stats.cv}};
    for (int col = 0; col < 3; ++col)
      m_statisModel->setData(m_statisModel->index(i, col),
                             SignalExport::number(metrics[col]));
  }
}

void DebugPageWgt::on_btnDelRows_clicked() {
  auto rows = ui->tableViewData->selectionModel()->selectedRows();
  if (rows.isEmpty())
    return;
  std::sort(rows.begin(), rows.end(),
            [](const QModelIndex &a, const QModelIndex &b) {
              return a.row() > b.row();
            });
  QVector<qint64> keys;
  for (const auto &row : rows)
    keys.append(m_measurementModel->rowKey(row.row()));
  const QString serial = ui->cbbDevice->currentData().toString();
  auto deviceIt = m_deviceDataBySerial.find(serial);
  if (deviceIt == m_deviceDataBySerial.end())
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

  deviceIt = m_deviceDataBySerial.find(serial);
  if (deviceIt == m_deviceDataBySerial.end())
    return;
  for (qint64 key : keys) {
    const int row = m_measurementModel->rowForKey(key);
    if (row < 0)
      continue;
    ui->chartWgt->removeOneRawData(row);
    m_measurementModel->removeRow(row);
    auto &scans = deviceIt.value().rawSignals;
    scans.erase(
        std::remove_if(scans.begin(), scans.end(),
                       [key](const RawScan &scan) { return scan.key == key; }),
        scans.end());
  }
  if (deviceIt.value().rawSignals.isEmpty()) {
    m_deviceDataBySerial.remove(serial);
    refreshDeviceCombo();
    rebuildCurrentDeviceView();
  } else {
    recomputeStatistics();
    updateSelection();
  }
}

void DebugPageWgt::on_btnClearAll_clicked() {
  const QString serial = ui->cbbDevice->currentData().toString();
  if (serial.isEmpty())
    return;

  QMessageBox confirmation(QMessageBox::Question, tr(""),
                           tr("你真的要删除当前表格的全部数据吗?"),
                           QMessageBox::Yes | QMessageBox::No, this);
  confirmation.button(QMessageBox::Yes)->setText(tr("清空数据"));
  confirmation.button(QMessageBox::No)->setText(tr("取消"));
  confirmation.setDefaultButton(QMessageBox::No);
  confirmation.setEscapeButton(QMessageBox::No);
  if (confirmation.exec() != QMessageBox::Yes)
    return;

  m_deviceDataBySerial.remove(serial);
  refreshDeviceCombo();
  rebuildCurrentDeviceView();
}

bool DebugPageWgt::exportData(const QString &dirPath, QString *errorMessage) {
  if (m_deviceDataBySerial.isEmpty()) {
    if (errorMessage)
      *errorMessage = tr("当前没有数据可以导出！");
    return false;
  }

  static auto safeFileNamePart = [](QString s) -> QString {
    s = s.trimmed();
    const QString invalid = QStringLiteral("<>:\"/\\|?*");
    for (int i = 0; i < s.size(); ++i) {
      const QChar ch = s.at(i);
      if (invalid.contains(ch) || ch.unicode() < 0x20)
        s[i] = QChar('_');
    }
    return s;
  };

  const QString timestamp =
      QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_hhmmss"));
  QStringList failedFiles;

  QDir dir(dirPath);
  for (auto it = m_deviceDataBySerial.begin(); it != m_deviceDataBySerial.end();
       ++it) {
    const QString serial = it.key();
    DeviceRawData &deviceData = it.value();
    if (const auto client = ClientOnlineDlg::clientBySerialNumber(serial))
      deviceData.client = *client;

    const QString fileName = QStringLiteral("%1Fluor_%2_%3.csv")
                                 .arg(deviceData.client.deviceType,
                                      safeFileNamePart(serial), timestamp);
    QString error;
    if (!writeDeviceCsv(dir.filePath(fileName), deviceData, &error))
      failedFiles << QStringLiteral("%1: %2").arg(fileName, error);
  }

  if (errorMessage)
    *errorMessage = failedFiles.join(QStringLiteral("\n"));
  return failedFiles.isEmpty();
}

void DebugPageWgt::on_btnExport_clicked() {
  const auto directory =
      QFileDialog::getExistingDirectory(this, tr("导出"), QDir::homePath());
  if (directory.isEmpty())
    return;
  QString error;
  if (!exportData(directory, &error)) {
    qWarning() << "Device calibration CSV export failed:" << error;
    QMessageBox::warning(this, tr("导出失败"), error);
  } else {
    qInfo() << "Device calibration CSV exported";
  }
}

void DebugPageWgt::on_btnAddFormula_clicked() {
  if (m_formulaModel->rowCount() >= 16)
    return;
  const int row = m_formulaModel->rowCount();
  m_formulaModel->appendRow(defaultFormulaRow());
  ui->tableViewFormula->selectRow(row);
  updateFormulaRowActions();
}

void DebugPageWgt::on_btnRmvFormula_clicked() {
  const auto selectedRows =
      ui->tableViewFormula->selectionModel()->selectedRows();
  const int row = selectedRows.isEmpty() ? -1 : selectedRows.first().row();
  if (m_formulaModel->rowCount() <= 1 || row < 0 ||
      row >= m_formulaModel->rowCount())
    return;
  m_formulaModel->removeRow(row);
  ui->tableViewFormula->selectRow(qMin(row, m_formulaModel->rowCount() - 1));
  updateFormulaRowActions();
}

void DebugPageWgt::ensureFormulaRowConstraints() {
  const int count = m_formulaModel->rowCount();
  if (count < 1)
    m_formulaModel->appendRow(defaultFormulaRow());
  else if (count > 16)
    m_formulaModel->removeRows(16, count - 16);
}

void DebugPageWgt::updateFormulaRowActions() {
  const int count = m_formulaModel->rowCount();
  ui->btnAddFormula->setEnabled(count < 16);
  const auto selectedRows =
      ui->tableViewFormula->selectionModel()->selectedRows();
  const int selected = selectedRows.isEmpty() ? -1 : selectedRows.first().row();
  ui->btnRmvFormula->setEnabled(count > 1 && selected >= 0 && selected < count);
}

QVector<DebugPageWgt::FormulaCfg> DebugPageWgt::currentFormulaList() const {
  QVector<FormulaCfg> v;
  const int rows = std::max(1, std::min(16, m_formulaModel->rowCount()));
  v.reserve(rows);

  for (int r = 0; r < rows; ++r) {
    FormulaCfg fc;
    fc.type = static_cast<FormulaType>(
        m_formulaModel->index(r, 0).data(Qt::EditRole).toInt());
    fc.p1 = static_cast<PeakType>(
        m_formulaModel->index(r, 1).data(Qt::EditRole).toInt());
    fc.p2 = static_cast<PeakType>(
        m_formulaModel->index(r, 2).data(Qt::EditRole).toInt());
    fc.p3 = static_cast<PeakType>(
        m_formulaModel->index(r, 3).data(Qt::EditRole).toInt());
    v.push_back(fc);
  }
  return v;
}

QString DebugPageWgt::formulaExpr(FormulaType t) const {
  switch (t) {
  case FormulaType::P1OverP2:
    return "P1/P2";
  case FormulaType::P1Only:
    return "P1";
  case FormulaType::P1PlusP2:
    return "P1+P2";
  case FormulaType::P1PlusP2PlusP3:
    return "P1+P2+P3";
  case FormulaType::P1PlusP2OverP3:
    return "(P1+P2)/P3";
  case FormulaType::P1OverP1PlusP2PlusP3:
    return "P1/(P1+P2+P3)";
  case FormulaType::P1OverP1PlusP2:
    return "P1/(P1+P2)";
  case FormulaType::P1OverP2PlusP3:
    return "P1/(P2+P3)";
  case FormulaType::P1OverP2OverP3:
    return "P1/P2/P3";
  default:
    return "F";
  }
}

QString DebugPageWgt::peakShortName(PeakType p) const {
  const QString name = EnumMappings::toText(p);
  return name.isEmpty() ? QStringLiteral("?") : name;
}

QString DebugPageWgt::formulaExprMapped(const FormulaCfg &fc) const {
  QString s = formulaExpr(fc.type); // 例如 "P1/(P2+P3)"
  s.replace("P1", peakShortName(fc.p1));
  s.replace("P2", peakShortName(fc.p2));
  s.replace("P3", peakShortName(fc.p3));
  return s; // 例如 "C/(T1+T2)"
}

void DebugPageWgt::syncModelsToFormula() {
  const auto formulas = currentFormulaList();
  QStringList labels;
  for (const auto &formula : formulas)
    labels.append(formulaExprMapped(formula));
  for (const auto &peak : m_peakVect)
    labels.append(tr("%1信号").arg(
        EnumMappings::toText(static_cast<PeakType>(peak.peakType))));
  for (const auto &peak : m_peakVect)
    labels.append(tr("%1本底").arg(
        EnumMappings::toText(static_cast<PeakType>(peak.peakType))));
  m_measurementModel->setResultHeaders(labels);
  m_statisModel->setRowCount(formulas.size());
  for (int row = 0; row < formulas.size(); ++row)
    m_statisModel->setHeaderData(row, Qt::Vertical,
                                 formulaExprMapped(formulas[row]));
}

void DebugPageWgt::setAnalyzerPeakInfo() {
  std::array<PeakInfo, kMaxUiPeaks> infos{};
  const std::size_t sz = std::min<std::size_t>(m_peakVect.size(), kMaxUiPeaks);
  for (std::size_t i = 0; i < sz; ++i) {
    infos[i] = PeakInfo{PeakType(m_peakVect[int(i)].peakType),
                        static_cast<uint32_t>(m_peakVect[int(i)].startPos),
                        static_cast<uint32_t>(m_peakVect[int(i)].endPos),
                        static_cast<uint32_t>(m_peakVect[int(i)].number)};
  }
  m_analyzer.setPeakInfo((sz ? &infos[0] : nullptr), sz);
}

void DebugPageWgt::onFormulaItemChanged(QStandardItem *) {
  if (m_loadingFormula)
    return;
  syncModelsToFormula();
  rebuildCurrentDeviceView();
}

void DebugPageWgt::onFormulaRowsChanged() {
  if (m_loadingFormula)
    return;
  // Every row is constructed with all four values; no blank-row repair
  // or recursive insertion is needed.
  syncModelsToFormula();
  rebuildCurrentDeviceView();
  ui->tableViewResult->viewport()->update();
  updateFormulaRowActions();
}

void DebugPageWgt::on_cbbCalcType_currentIndexChanged(int index) {
  if (!m_peakModel || index < 0)
    return;

  setAnalyzerPeakInfo();
  rebuildCurrentDeviceView();
}

void DebugPageWgt::applyPeakRangesToRawView() {
  QTableView *view = ui->tableViewData; // 原始数据表视图
  if (!view || !view->model())
    return;

  const int cols = m_measurementModel->rawColumnCount();
  if (cols <= 0)
    return;

  // 若无峰设置→显示全部列
  if (m_peakVect.isEmpty()) {
    for (int c = 0; c < cols; ++c)
      view->setColumnHidden(c, false);
    return;
  }

  // 先全部隐藏，再按每个峰区间打开
  for (int c = 0; c < cols; ++c)
    view->setColumnHidden(c, true);

  for (const PeakPo &p : m_peakVect) {
    // 将窗口夹紧到当前采样列。
    int L = static_cast<int>(std::min(p.startPos, p.endPos));
    int R = static_cast<int>(std::max(p.startPos, p.endPos));
    L = std::max(0, std::min(L, cols - 1));
    R = std::max(0, std::min(R, cols - 1));
    for (int c = L; c <= R; ++c)
      view->setColumnHidden(c, false);
  }
}

bool DebugPageWgt::hasPeakRangeOutsidePointCount(int pointCount) const {
  for (const PeakPo &peak : m_peakVect) {
    if (static_cast<int>(peak.startPos) > pointCount ||
        static_cast<int>(peak.endPos) > pointCount) {
      return true;
    }
  }
  return false;
}

void DebugPageWgt::on_btnEditFormula_clicked() {
  auto index = ui->tableViewFormula->currentIndex();
  if (!index.isValid() && m_formulaModel->rowCount() > 0)
    index = m_formulaModel->index(0, 0);
  if (!index.isValid())
    return;
  ui->tableViewFormula->setCurrentIndex(index);
  ui->tableViewFormula->edit(index);
}
