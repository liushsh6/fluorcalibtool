#include "DebugPageWgt.h"

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QHeaderView>
#include <QMessageBox>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QScopedValueRollback>
#include <algorithm>
#include <array>
#include <cmath>

#include "middle/delegate/ComboBoxDelegate.h"
#include "middle/delegate/DoubleSpinBoxDelegate.h"
#include "middle/delegate/SpinBoxDelegate.h"
#include "middle/service/DataSrv.h"
#include "database/po/PoCleanup.h"
#include "public/network/DeviceServer.h"
#include "middle/service/SignalExport.h"
#include "settings/DbgCfg.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "widgets/dialog/NewItemDlg.h"
#include "ui_DebugPageWgt.h"

namespace {
constexpr int kMaxUiPeaks = static_cast<int>(kMaxPeaks);
constexpr int kDefaultPoint = 600; // 默认采样点数
constexpr size_t kMaxRawBytes = 2560; // 安全上限（与设备协议保持一致）

} // namespace

DebugPageWgt::DebugPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::DebugPageWgt) {
  ui->setupUi(this);
  initPeak();
  initModel();
  initFormula();
}

DebugPageWgt::~DebugPageWgt() { delete ui; }

void DebugPageWgt::applyTheme(ThemeMode theme) {
  IPageWidget::applyTheme(theme);
  if (ui && ui->chartWgt)
    ui->chartWgt->applyTheme(theme);
}

void DebugPageWgt::onEnter(EPageModel) {
  connect(&DeviceServer::instance(), &DeviceServer::signalAcqReceivedFromDevice,
          this, &DebugPageWgt::onSignalAcqReceivedFromDevice);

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

void DebugPageWgt::save() { saveConfig(); }

bool DebugPageWgt::confirmCloseWithCachedData() {
  if (m_deviceDataBySerial.isEmpty())
    return true;

  return QMessageBox::question(this, tr("提示"),
                               tr("退出后数据不再保留，是否确定退出？"),
                               QMessageBox::Yes | QMessageBox::No,
                               QMessageBox::No) == QMessageBox::Yes;
}

void DebugPageWgt::loadConfig() {
  DbgCfg cfg;
  cfg::App::instance().read(cfg);

  // 1) 清空旧状态
  m_peakVect.clear();
  m_delPeakVect.clear();

  // 写表格不触发 itemChanged
  QSignalBlocker bk(m_peakModel);

  // 2) 峰窗口装载：数量限定 2~5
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
      auto p = QSharedPointer<PeakPo>::create();
      p->m_startPos = i * 150;
      p->m_endPos = i * 150 + 150;
      p->m_number = 20;
      p->m_peakType = static_cast<PeakType>(i);
      m_peakVect.append(p);
    }
  } else {
    for (int i = 0; i < peakCount; ++i) {
      auto p = QSharedPointer<PeakPo>::create();
      p->m_startPos = cfg.m_pos1Vect[i];
      p->m_endPos = cfg.m_pos2Vect[i];
      p->m_number = cfg.m_numberVect[i];
      p->m_peakType = static_cast<PeakType>(i);
      m_peakVect.append(p);
    }
  }

  // 3) UI 可见行 + 下拉
  ui->cbbPeak->setCurrentIndex(peakCount - 2);
  for (int i = 0; i < kMaxUiPeaks; ++i)
    ui->tableViewPeak->setRowHidden(i, i >= peakCount);
  ui->tableViewResult->setColumnHidden(4, peakCount < kMaxUiPeaks);

  // 4) 回灌表格（EditRole）
  for (int i = 0; i < peakCount; ++i) {
    m_peakModel->setData(m_peakModel->index(i, 0), m_peakVect[i]->m_startPos,
                         Qt::EditRole);
    m_peakModel->setData(m_peakModel->index(i, 1), m_peakVect[i]->m_endPos,
                         Qt::EditRole);
    m_peakModel->setData(m_peakModel->index(i, 2), m_peakVect[i]->m_number,
                         Qt::EditRole);
  }

  int requiredPointCount =
      std::max(ui->sbxPointCount->minimum(), cfg.m_pointCount);
  for (const PeakPtr &peak : m_peakVect) {
    if (!peak)
      continue;
    requiredPointCount =
        std::max(requiredPointCount,
                 static_cast<int>(std::max(peak->m_startPos, peak->m_endPos)));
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

  // 5) 算法 & 去本底
  ui->cbbCalcType->setCurrentIndex(static_cast<int>(cfg.m_peakAlgor));
  ui->cbxIsRemove->setChecked(cfg.m_isRemoveBase);
  ui->chartWgt->setPeakAlgor(ui->cbbCalcType->currentIndex());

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

      for (int i = 0; i < formulaCount; ++i) {
        auto mk = [](QVariant v) {
          auto *it = new QStandardItem();
          it->setData(v, Qt::EditRole);
          return it;
        };
        QList<QStandardItem *> row;
        row << mk(int(cfg.m_formulaTypeVect[i]))
            << mk(int(cfg.m_formulaP1Vect[i]))
            << mk(int(cfg.m_formulaP2Vect[i]))
            << mk(int(cfg.m_formulaP3Vect[i]));
        m_formulaModel->appendRow(row);
      }
    }

    if (m_formulaModel->rowCount() == 0) {
      // 缺省：P1/P2（C,T1,T2）
      auto mk = [](QVariant v) {
        auto *it = new QStandardItem();
        it->setData(v, Qt::EditRole);
        return it;
      };
      QList<QStandardItem *> row;
      row << mk(int(FormulaType::P1OverP2)) << mk(int(PeakType::PT_C))
          << mk(int(PeakType::PT_T1)) << mk(int(PeakType::PT_T2));
      m_formulaModel->appendRow(row);
    }

    m_loadingFormula = false;
  } // <<< 加载完毕，恢复公式联动

  ensureFormulaRowConstraints();
  syncModelsToFormula();
  setAnalyzerPeakInfo();
  ui->chartWgt->setPeakVect(m_peakVect);
  ui->chartWgt->drawPeakRanges();
}

void DebugPageWgt::saveConfig() {
  DbgCfg cfg;
  cfg.m_pointCount = ui->sbxPointCount->value();
  cfg.m_isRemoveBase = ui->cbxIsRemove->isChecked();
  cfg.m_peakAlgor = static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());

  // 峰值参数：以组合框为准
  const int count = ui->cbbPeak->currentIndex() + 2;
  cfg.m_pos1Vect.clear();
  cfg.m_pos2Vect.clear();
  cfg.m_numberVect.clear();
  for (int i = 0; i < count && i < m_peakVect.size(); ++i) {
    cfg.m_pos1Vect.push_back(m_peakVect[i]->m_startPos);
    cfg.m_pos2Vect.push_back(m_peakVect[i]->m_endPos);
    cfg.m_numberVect.push_back(m_peakVect[i]->m_number);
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

bool DebugPageWgt::setPeakRange(int index, int start, int end) {
  if (index < 0 || index >= m_peakVect.size() ||
      !m_peakVect[index] || start < 0 || start >= end ||
      end > m_pointCount)
    return false;
  const PeakPtr peak = m_peakVect[index];
  if (peak->m_startPos == static_cast<quint32>(start) &&
      peak->m_endPos == static_cast<quint32>(end))
    return true;
  peak->m_startPos = static_cast<quint32>(start);
  peak->m_endPos = static_cast<quint32>(end);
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

  auto rp = m_peakVect[row];
  switch (item->column()) {
  case 0:
    rp->m_startPos = item->data(Qt::EditRole).toInt();
    break;
  case 1:
    rp->m_endPos = item->data(Qt::EditRole).toInt();
    break;
  case 2:
    rp->m_number = item->data(Qt::EditRole).toInt();
    break;
  default:
    break;
  }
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
    QMessageBox::warning(
        this, tr("警告"),
        tr("峰值区间超出采样点数，无法修改采样点数！"));
    return;
  }

  m_pointCount = pointCount;
  if (m_peakDelegate)
    m_peakDelegate->setMaximum(pointCount);
  ui->chartWgt->setPointCount(pointCount);
  emit peakRangesChanged();
}

void DebugPageWgt::onSelectModel(const QItemSelection &selected,
                                 const QItemSelection &deselected) {
  // 同步两张表的行选中
  auto *src = qobject_cast<QItemSelectionModel *>(sender());
  if (!src)
    return;
  auto *dst = (src == ui->tableViewData->selectionModel())
                  ? ui->tableViewResult->selectionModel()
                  : ui->tableViewData->selectionModel();

  disconnect(dst, &QItemSelectionModel::selectionChanged, this,
             &DebugPageWgt::onSelectModel);

  for (const QModelIndex &index : selected.indexes())
    dst->select(index, QItemSelectionModel::Select | QItemSelectionModel::Rows);
  for (const QModelIndex &index : deselected.indexes())
    dst->select(index,
                QItemSelectionModel::Deselect | QItemSelectionModel::Rows);

  connect(dst, &QItemSelectionModel::selectionChanged, this,
          &DebugPageWgt::onSelectModel);

  // 根据“原始数据表”的选中行，高亮图表中的曲线
  int row = -1;
  if (ui->tableViewData->selectionModel() &&
      ui->tableViewData->selectionModel()->hasSelection()) {
    const auto rows = ui->tableViewData->selectionModel()->selectedRows();
    if (!rows.isEmpty())
      row = rows.first().row();
  }
  if (ui->chartWgt)
    ui->chartWgt->setCurrentRow(row);
}

void DebugPageWgt::onSignalAcqReceivedFromDevice(QByteArray data,
                                                 uint32_t sampleCount,
                                                 bool compressed,
                                                 QString serialNumber) {
  auto finishOneFrame = [&]() {
    m_runTimes++;
    if (m_runTimes >= ui->sbxCount->value()) {
      emit changeEnable(true);
    }
  };

  if (compressed) {
    finishOneFrame();
    QMessageBox::warning(this, tr("警告"), tr("暂不支持压缩采样数据"));
    return;
  }

  const uint32_t requestedPointCount = static_cast<uint32_t>(m_pointCount);
  const quint64 expectedByteCount =
      static_cast<quint64>(requestedPointCount) * sizeof(uint16_t);
  if (sampleCount != requestedPointCount ||
      static_cast<quint64>(data.size()) != expectedByteCount) {
    finishOneFrame();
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
    finishOneFrame();
    QMessageBox::warning(this, tr("警告"), errorMessage);
    return;
  }

  ComputedSignalRow computedRow;
  if (!computeSignalRow(rawSignal, computedRow, &errorMessage)) {
    finishOneFrame();
    QMessageBox::warning(this, tr("警告"), errorMessage);
    return;
  }

  DeviceRawData &deviceData = m_deviceDataBySerial[serialNumber];
  if (const auto client = ClientOnlineDlg::clientBySerialNumber(serialNumber)) {
    deviceData.client = *client;
  } else {
    deviceData.client.serialNumber = serialNumber;
  }
  deviceData.rawSignals.append(rawSignal);

  const QString selectedSerial = ui->cbbDevice->currentData().toString();
  refreshDeviceCombo(selectedSerial.isEmpty() ? serialNumber : selectedSerial);

  if (ui->cbbDevice->currentData().toString() == serialNumber) {
    appendComputedRowToView(computedRow);
    recomputeStatistics();
  }

  finishOneFrame();
}

bool DebugPageWgt::decodeRawSignal(const QByteArray &data, uint32_t sampleCount,
                                   std::vector<uint16_t> &rawSignal,
                                   QString &errorMessage) const {
  int nbytes = std::min(data.size(), static_cast<int>(kMaxRawBytes));
  if (sampleCount > 0) {
    const int declaredBytes =
        static_cast<int>(std::min<uint32_t>(sampleCount, kMaxRawBytes / 2) * 2);
    nbytes = std::min(nbytes, declaredBytes);
  }
  nbytes -= nbytes % 2;
  if (nbytes <= 0) {
    errorMessage = tr("数据长度异常");
    return false;
  }

  rawSignal.resize(static_cast<size_t>(nbytes / 2));
  for (int i = 0; i < static_cast<int>(rawSignal.size()); ++i) {
    const auto hi = static_cast<uint8_t>(data.at(i * 2));
    const auto lo = static_cast<uint8_t>(data.at(i * 2 + 1));
    rawSignal[static_cast<size_t>(i)] =
        static_cast<uint16_t>((uint16_t(hi) << 8) | uint16_t(lo));
  }
  return true;
}

bool DebugPageWgt::computeSignalRow(const std::vector<uint16_t> &raw,
                                    ComputedSignalRow &row,
                                    QString *errorMessage) {
  row = ComputedSignalRow{};
  setAnalyzerPeakInfo();
  if (m_analyzer.findPeaksPos(raw.data(), raw.size()))
    m_analyzer.calcPeaksResult(
        static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex()),
        ui->cbxIsRemove->isChecked());
  row.analysis = m_analyzer.analysis();
  if (!row.analysis.complete) {
    row.analysis.algorithm =
        static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());
    row.analysis.removeBaseline = ui->cbxIsRemove->isChecked();
  }
  for (int i = 0; i < kMaxUiPeaks; ++i) {
    const auto type = static_cast<PeakType>(i);
    const auto peak =
        std::find_if(row.analysis.peaks.begin(), row.analysis.peaks.end(),
                     [type](const PeakAnalysis &p) {
                       return p.config.type == type && p.calculated;
                     });
    row.resultCells << (peak == row.analysis.peaks.end() ? kInvalidSignalResult
                                                         : peak->baseline);
  }
  for (const auto &fc : currentFormulaList()) {
    const auto calculation =
        m_analyzer.evaluateFormula(fc.p1, fc.p2, fc.p3, fc.type);
    row.formulas.append(calculation);
    row.resultCells << calculation.result;
  }
  if (errorMessage)
    *errorMessage = QString::fromStdString(row.analysis.error);
  return !raw.empty();
}

void DebugPageWgt::appendComputedRowToView(const ComputedSignalRow &row) {
  QList<QStandardItem *> dataItems;
  dataItems.reserve(static_cast<int>(row.analysis.raw.size()));
  for (uint16_t v : row.analysis.raw) {
    auto *it = new QStandardItem();
    it->setData(v, Qt::EditRole);
    dataItems.append(it);
  }
  if (m_dataModel->columnCount() < dataItems.size()) {
    const int previousColumns = m_dataModel->columnCount();
    m_dataModel->setColumnCount(dataItems.size());
    for (int i = previousColumns; i < dataItems.size(); ++i)
      m_dataModel->setHeaderData(i, Qt::Horizontal, QString::number(i));
  }
  m_dataModel->appendRow(dataItems);
  applyPeakRangesToRawView();

  ui->chartWgt->appendRawData(row.analysis);

  QList<QStandardItem *> resultItems;
  resultItems.reserve(row.resultCells.size());
  for (const double cell : row.resultCells) {
    auto *it = new QStandardItem();
    it->setData(std::isfinite(cell) ? QVariant(cell)
                                    : QVariant(QStringLiteral("N/A")),
                Qt::EditRole);
    const int formulaIndex = resultItems.size() - kMaxUiPeaks;
    it->setToolTip(SignalExport::number(cell));
    if (formulaIndex >= 0 && formulaIndex < row.formulas.size() &&
        !row.formulas[formulaIndex].error.empty())
      it->setToolTip(
          QString::fromStdString(row.formulas[formulaIndex].error));
    else if (!row.analysis.complete)
      it->setToolTip(QString::fromStdString(row.analysis.error));
    resultItems.append(it);
  }
  if (m_resultModel->columnCount() < resultItems.size())
    m_resultModel->setColumnCount(resultItems.size());
  m_resultModel->appendRow(resultItems);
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
  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_dataModel->setColumnCount(kDefaultPoint);
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  m_statisModel->removeRows(0, m_statisModel->rowCount());
  ui->chartWgt->removeAllRawData();
  applyPeakRangesToRawView();

  const QString serial = ui->cbbDevice->currentData().toString();
  if (serial.isEmpty())
    return;

  auto it = m_deviceDataBySerial.constFind(serial);
  if (it == m_deviceDataBySerial.cend())
    return;

  for (const auto &raw : it.value().rawSignals) {
    ComputedSignalRow row;
    if (computeSignalRow(raw, row))
      appendComputedRowToView(row);
  }

  recomputeStatistics();
}

bool DebugPageWgt::writeDeviceCsv(const QString &filePath,
                                  const DeviceRawData &deviceData,
                                  QString *errorMessage) {
  if (deviceData.rawSignals.isEmpty()) {
    if (errorMessage)
      *errorMessage = tr("当前没有数据可以导出！");
    return false;
  }
  QStringList labels;
  QVector<int> columns;
  for (const auto &peak : m_peakVect) {
    if (!peak)
      continue;
    const int column = static_cast<int>(peak->m_peakType);
    labels << m_resultModel->headerData(column, Qt::Horizontal).toString();
    columns << column;
  }
  const int baselineColumns = columns.size();
  const auto formulas = currentFormulaList();
  for (int i = 0; i < formulas.size(); ++i) {
    labels << formulaExprMapped(formulas[i]);
    columns << kMaxUiPeaks + i;
  }
  QVector<SignalAnalysis> analyses;
  SignalExport::Rows results;
  for (const auto &raw : deviceData.rawSignals) {
    ComputedSignalRow computed;
    computeSignalRow(raw, computed);
    QVector<double> values;
    for (int column : columns)
      values << computed.resultCells.value(column, kInvalidSignalResult);
    results.append(std::move(values));
    analyses.append(std::move(computed.analysis));
  }
  return SignalExport::save(filePath, [&](QTextStream &stream) {
    SignalExport::signalTable(stream, tr("原始数据"), analyses);
    SignalExport::results(stream, tr("结果"), labels, results);
    SignalExport::statisticsTable(stream, labels.mid(baselineColumns), results,
                                 baselineColumns);
  }, errorMessage);
}

void DebugPageWgt::initModel() {
  m_dataModel = new QStandardItemModel(0, kDefaultPoint, this);
  m_resultModel = new QStandardItemModel(0, kMaxUiPeaks, this);
  m_statisModel = new QStandardItemModel(0, 3, this);

  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});

  m_resultModel->setHorizontalHeaderLabels({"B_C", "B_T1", "B_T2", "B_T3", "B_T4"});
  ui->tableViewData->setToolTip(
      tr("未处理的原始采样信号；本底列为本次计算值，未去本底时为0。"));

  for (int i = 0; i < m_dataModel->columnCount(); ++i)
    m_dataModel->setHeaderData(i, Qt::Horizontal, QString::number(i));
  ui->tableViewData->setModel(m_dataModel);
  ui->tableViewResult->setModel(m_resultModel);
  for (auto *table :
       {ui->tableViewData, ui->tableViewResult, ui->tableViewStatis})
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui->tableViewStatis->setModel(m_statisModel);

  ui->tableViewStatis->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  // evenFill(ui->tableViewStatis);

  ui->tableViewResult->setItemDelegate(new DoubleSpinBoxDelegate(7));
  auto *stDelegate = new DoubleSpinBoxDelegate(7);
  stDelegate->setRange(0, 65535);
  ui->tableViewStatis->setItemDelegate(stDelegate);

  ui->tableViewResult->verticalHeader()->hide();
  ui->tableViewData->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  ui->tableViewResult->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

  // 同步选中
  connect(ui->tableViewData->selectionModel(),
          &QItemSelectionModel::selectionChanged, this,
          &DebugPageWgt::onSelectModel);
  connect(ui->tableViewResult->selectionModel(),
          &QItemSelectionModel::selectionChanged, this,
          &DebugPageWgt::onSelectModel);

  // 同步垂直滚动
  auto *sbData = ui->tableViewData->verticalScrollBar();
  auto *sbResult = ui->tableViewResult->verticalScrollBar();
  connect(sbData, &QScrollBar::valueChanged, this, [sbResult](int v) {
    if (sbResult->value() != v)
      sbResult->setValue(v);
  });
  connect(sbResult, &QScrollBar::valueChanged, this, [sbData](int v) {
    if (sbData->value() != v)
      sbData->setValue(v);
  });

  // updateResultHeaderLabel(QStringLiteral("B"), true);
}

void DebugPageWgt::initFormula() {
  m_formulaModel = new QStandardItemModel(0, 4, this);
  m_formulaModel->setHorizontalHeaderLabels({tr("公式"), "P1", "P2", "P3"});
  ui->tableViewFormula->setModel(m_formulaModel);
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

  // P1/P2/P3 下拉（C/T1～T4）
  QMap<QVariant, QString> pMap;
  pMap[int(PeakType::PT_C)] = "C";
  pMap[int(PeakType::PT_T1)] = "T1";
  pMap[int(PeakType::PT_T2)] = "T2";
  pMap[int(PeakType::PT_T3)] = "T3";
  pMap[int(PeakType::PT_T4)] = "T4";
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

  // connect(ui->cbbCalcType,
  // QOverload<int>::of(&QComboBox::currentIndexChanged),
  //         this, &DebugPageWgt::on_cbbCalcType_currentIndexChanged);
  // connect(ui->cbxIsRemove, &QCheckBox::stateChanged, this,
  //         &DebugPageWgt::on_cbxIsRemove_stateChanged);

  // 至少1条
  if (m_formulaModel->rowCount() == 0) {
    auto mk = [](QVariant v) {
      auto *it = new QStandardItem();
      it->setData(v, Qt::EditRole);
      return it;
    };
    QList<QStandardItem *> row;
    row << mk(int(FormulaType::P1OverP2)) << mk(int(PeakType::PT_C))
        << mk(int(PeakType::PT_T1)) << mk(int(PeakType::PT_T2));
    m_formulaModel->appendRow(row);
  }
  ensureFormulaRowConstraints();
  syncModelsToFormula();
}

void DebugPageWgt::on_btnTest_clicked() {
  const auto client = ClientOnlineDlg::selectedClient();
  if (!client) {
    QMessageBox::warning(this, tr("警告"), tr("正在等待仪器主动连接..."));
    return;
  }

  m_runTimes = 0;
  emit changeEnable(false);

  if (!DeviceServer::instance().sendSignalAcq(
          client->ip, static_cast<uint32_t>(ui->sbxPointCount->value()),
          static_cast<uint32_t>(ui->sbxCount->value()),
          static_cast<uint32_t>(ui->sbxInterval->value() * 1000))) {
    QMessageBox::warning(this, tr("警告"), tr("发送测量命令失败"));
    emit changeEnable(true);
  }
}

void DebugPageWgt::initPeak() {
  m_peakModel = new QStandardItemModel(kMaxUiPeaks, 3, this);
  m_peakModel->setHeaderData(0, Qt::Vertical, QString("C"));
  m_peakModel->setHeaderData(1, Qt::Vertical, QString("T1"));
  m_peakModel->setHeaderData(2, Qt::Vertical, QString("T2"));
  m_peakModel->setHeaderData(3, Qt::Vertical, QString("T3"));
  m_peakModel->setHeaderData(4, Qt::Vertical, QString("T4"));

  m_peakModel->setHeaderData(0, Qt::Vertical, (int)PeakType::PT_C,
                             Qt::UserRole);
  m_peakModel->setHeaderData(1, Qt::Vertical, (int)PeakType::PT_T1,
                             Qt::UserRole);
  m_peakModel->setHeaderData(2, Qt::Vertical, (int)PeakType::PT_T2,
                             Qt::UserRole);
  m_peakModel->setHeaderData(3, Qt::Vertical, (int)PeakType::PT_T3,
                             Qt::UserRole);
  m_peakModel->setHeaderData(4, Qt::Vertical, (int)PeakType::PT_T4,
                             Qt::UserRole);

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
  const int newCount = index + 2;
  const int oldCount = m_peakVect.size();
  ui->tableViewResult->setColumnHidden(4, newCount < kMaxUiPeaks);

  if (newCount > oldCount) {
    for (int i = oldCount; i < newCount; ++i) {
      PeakPtr p;
      if (!m_delPeakVect.isEmpty()) {
        p = m_delPeakVect.takeLast();
      } else {
        p = QSharedPointer<PeakPo>::create();
        p->m_id = -1;
        p->m_startPos = 0;
        p->m_endPos = 100;
        p->m_number = 20;
        p->m_peakType = static_cast<PeakType>(i);
      }
      ui->tableViewPeak->setRowHidden(m_peakVect.size(), false);
      m_peakModel->setData(m_peakModel->index(i, 0), p->m_startPos,
                           Qt::EditRole);
      m_peakModel->setData(m_peakModel->index(i, 1), p->m_endPos, Qt::EditRole);
      m_peakModel->setData(m_peakModel->index(i, 2), p->m_number, Qt::EditRole);
      m_peakVect.append(p);
    }
  } else if (newCount < oldCount) {
    for (int i = oldCount - 1; i >= newCount; --i) {
      PeakPtr p = m_peakVect.takeLast();
      m_delPeakVect.append(p);
      ui->tableViewPeak->setRowHidden(m_peakVect.size(), true);
    }
  }

  setAnalyzerPeakInfo();
  ui->chartWgt->setPeakVect(m_peakVect);
  rebuildCurrentDeviceView();
  emit peakRangesChanged();
}

void DebugPageWgt::on_btnCalcResult_clicked() { recomputeStatistics(); }

void DebugPageWgt::on_btnAsNewReagent_clicked() {
  const auto formulas = currentFormulaList();
  if (formulas.size() > kMaxSubItems) {
    QMessageBox::warning(this, tr("提示"),
                         tr("新试剂最多支持 %1 个检测项目，请将公式调整到 %1 个以内。")
                             .arg(kMaxSubItems));
    return;
  }

  for (const auto &peak : m_peakVect) {
    if (!peak || peak->m_startPos >= peak->m_endPos ||
        peak->m_endPos > static_cast<quint32>(m_pointCount) ||
        peak->m_number == 0) {
      QMessageBox::warning(this, tr("提示"),
                           tr("请检查峰值区间和取值数量：终点必须大于起点，区间不能超出采样点数，取值数量必须大于 0。"));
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
    const std::array<PeakType, 3> parameters{{formula.p1, formula.p2, formula.p3}};
    bool valid = formula.type < FormulaType::Count;
    for (int i = 0; i < usedParameters && valid; ++i)
      valid = std::any_of(m_peakVect.cbegin(), m_peakVect.cend(),
                          [&](const PeakPtr &peak) {
                            return peak && peak->m_peakType == parameters[i];
                          });
    if (!valid) {
      QMessageBox::warning(this, tr("提示"),
                           tr("第 %1 个公式使用了当前检测卡未配置的峰，请先调整公式。")
                               .arg(row + 1));
      return;
    }
  }

  NewItemDlg dialog(this);
  dialog.setWindowTitle(tr("作为新试剂"));
  dialog.setFixedCollectingPoints(m_pointCount);
  if (dialog.exec() != QDialog::Accepted)
    return;

  auto item = dialog.getData(formulas.size());
  item->m_peakAlgor = static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());
  item->m_isRemoveBase = ui->cbxIsRemove->isChecked();
  for (const auto &peak : item->m_peakPtrVect)
    peak->m_itemPtr.clear();
  item->m_peakPtrVect.clear();
  for (const auto &source : m_peakVect) {
    auto peak = QSharedPointer<PeakPo>::create();
    peak->m_id = -1;
    peak->m_peakType = source->m_peakType;
    peak->m_startPos = source->m_startPos;
    peak->m_endPos = source->m_endPos;
    peak->m_number = source->m_number;
    peak->m_itemPtr = item;
    item->m_peakPtrVect.append(peak);
  }
  for (int i = 0; i < formulas.size(); ++i) {
    const auto &formula = formulas[i];
    const auto &sub = item->m_subItemPtrVect[i];
    sub->m_formulaType = formula.type;
    sub->m_p1 = formula.p1;
    sub->m_p2 = formula.p2;
    sub->m_p3 = formula.p3;
  }

  auto *model = DataSrv::instance().model();
  QString errorMessage;
  if (!model->pushBack(item, {}, &errorMessage)) {
    PoCleanup::detachAndFree(item);
    QMessageBox::warning(this, tr("保存失败"),
                         tr("新试剂保存失败：%1").arg(errorMessage));
    return;
  }
  const auto id = item->m_id;
  PoCleanup::detachAndFree(item);
  model->firstPage();
  for (int row = 0; row < model->rowCount(); ++row) {
    if (model->atRow(row)->m_id == id) {
      DataSrv::instance().setSelectRow(row);
      emit reagentCreated(row);
      return;
    }
  }
  QMessageBox::information(this, tr("提示"),
                           tr("新试剂已保存，请在主页中选择后继续配置。"));
}

void DebugPageWgt::recomputeStatistics() {
  const auto formulas = currentFormulaList();
  m_statisModel->setRowCount(formulas.size());
  for (int i = 0; i < formulas.size(); ++i) {
    m_statisModel->setHeaderData(i, Qt::Vertical,
                                 formulaExprMapped(formulas[i]));
    std::vector<double> values;
    for (int row = 0; row < m_resultModel->rowCount(); ++row) {
      bool ok = false;
      const double value = m_resultModel->index(row, i + kMaxUiPeaks)
                               .data(Qt::EditRole)
                               .toDouble(&ok);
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
  const QString serial = ui->cbbDevice->currentData().toString();
  auto deviceIt = m_deviceDataBySerial.find(serial);
  if (deviceIt == m_deviceDataBySerial.end())
    return;

  if (QMessageBox::question(this, tr(""), tr("你真的要删除选中行的数据吗?")) ==
      QMessageBox::No)
    return;

  const auto sel = ui->tableViewData->selectionModel()->selectedIndexes();
  QSet<int> rowsSet;
  for (const auto &idx : sel)
    rowsSet.insert(idx.row());
  QList<int> rows = rowsSet.values();
  std::sort(rows.begin(), rows.end(), std::greater<int>());

  for (int row : rows) {
    m_dataModel->removeRow(row);
    m_resultModel->removeRow(row);
    ui->chartWgt->removeOneRawData(row);
    deviceIt.value().rawSignals.removeAt(row);
  }

  if (deviceIt.value().rawSignals.isEmpty()) {
    m_deviceDataBySerial.remove(serial);
    refreshDeviceCombo();
    rebuildCurrentDeviceView();
    return;
  }

  recomputeStatistics();
}

void DebugPageWgt::on_btnClearAll_clicked() {
  const QString serial = ui->cbbDevice->currentData().toString();
  if (serial.isEmpty())
    return;

  if (QMessageBox::question(this, tr(""),
                            tr("你真的要删除当前表格的全部数据吗?")) ==
      QMessageBox::No)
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
  if (!exportData(directory, &error))
    QMessageBox::warning(this, tr("导出失败"), error);
}

void DebugPageWgt::on_btnAddFormula_clicked() {
  // 计算插入位置：若有选中，则插在最后一个选中行之后；否则追加到末尾
  int insertRow = m_formulaModel->rowCount();
  if (ui->tableViewFormula->selectionModel() &&
      ui->tableViewFormula->selectionModel()->hasSelection()) {
    const auto rows = ui->tableViewFormula->selectionModel()->selectedRows();
    if (!rows.isEmpty())
      insertRow = rows.last().row() + 1;
  }

  auto mk = [](QVariant v) {
    auto *it = new QStandardItem();
    it->setData(v, Qt::EditRole);
    return it;
  };
  QList<QStandardItem *> rowItems;
  rowItems << mk(int(FormulaType::P1OverP2)) << mk(int(PeakType::PT_C))
           << mk(int(PeakType::PT_T1)) << mk(int(PeakType::PT_T2));

  m_formulaModel->insertRow(insertRow, rowItems);

  // 选中新插入的行
  if (ui->tableViewFormula->selectionModel()) {
    ui->tableViewFormula->selectionModel()->clearSelection();
    ui->tableViewFormula->selectionModel()->select(
        m_formulaModel->index(insertRow, 0),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
  }
}

void DebugPageWgt::on_btnRmvFormula_clicked() {
  const int total = m_formulaModel->rowCount();
  if (total <= 1) {
    QMessageBox::information(this, tr("提示"), tr("至少保留一条公式"));
    return;
  }

  QList<int> rows;
  if (ui->tableViewFormula->selectionModel() &&
      ui->tableViewFormula->selectionModel()->hasSelection()) {
    const auto selRows = ui->tableViewFormula->selectionModel()->selectedRows();
    for (const auto &idx : selRows)
      rows.push_back(idx.row());
  } else {
    rows.push_back(total - 1); // 没选则删最后一行
  }
  std::sort(rows.begin(), rows.end());

  // 不能删到 0 行：允许删除的最大数量为 total-1
  const int maxDeletable = total - 1;
  if (rows.size() > maxDeletable)
    rows = rows.mid(0, maxDeletable);

  // 逆序删除
  std::sort(rows.begin(), rows.end(), std::greater<int>());
  for (int r : rows) {
    if (r >= 0 && r < m_formulaModel->rowCount())
      m_formulaModel->removeRow(r);
  }

  // 调整选中到有效行
  const int lastRow = m_formulaModel->rowCount() - 1;
  if (lastRow >= 0 && ui->tableViewFormula->selectionModel()) {
    ui->tableViewFormula->selectionModel()->clearSelection();
    ui->tableViewFormula->selectionModel()->select(
        m_formulaModel->index(std::min(lastRow, std::max(0, lastRow)), 0),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
  }
}

void DebugPageWgt::ensureFormulaRowConstraints() {
  int rows = m_formulaModel->rowCount();
  if (rows < 1) {
    auto mk = [](QVariant v) {
      auto *it = new QStandardItem();
      it->setData(v, Qt::EditRole);
      return it;
    };
    QList<QStandardItem *> row;
    row << mk(int(FormulaType::P1OverP2)) << mk(int(PeakType::PT_C))
        << mk(int(PeakType::PT_T1)) << mk(int(PeakType::PT_T2));
    m_formulaModel->appendRow(row);
  } else if (rows > 16) {
    m_formulaModel->removeRows(16, rows - 16);
  }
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
  switch (p) {
  case PeakType::PT_C:
    return "C";
  case PeakType::PT_T1:
    return "T1";
  case PeakType::PT_T2:
    return "T2";
  case PeakType::PT_T3:
    return "T3";
  case PeakType::PT_T4:
    return "T4";
  default:
    return "?";
  }
}

QString DebugPageWgt::formulaExprMapped(const FormulaCfg &fc) const {
  QString s = formulaExpr(fc.type); // 例如 "P1/(P2+P3)"
  s.replace("P1", peakShortName(fc.p1));
  s.replace("P2", peakShortName(fc.p2));
  s.replace("P3", peakShortName(fc.p3));
  return s; // 例如 "C/(T1+T2)"
}

void DebugPageWgt::updateResultHeaderLabel(int row, const QString &label,
                                           bool adjustColumnWidth) {
  if (!m_resultModel)
    return;

  m_resultModel->setHeaderData(row, Qt::Horizontal, label);

  if (adjustColumnWidth && ui && ui->tableViewResult)
    ui->tableViewResult->resizeColumnToContents(row);
}

void DebugPageWgt::syncModelsToFormula() {
  const auto flist = currentFormulaList();
  const int n = flist.size();

  m_resultModel->setColumnCount(n + kMaxUiPeaks);
  for (int c = 0; c < n; ++c) {
    if (flist[c].type == FormulaType::P1OverP1PlusP2PlusP3) {
      updateResultHeaderLabel(c + kMaxUiPeaks, formulaExprMapped(flist[c]),
                              true);
    } else {
      m_resultModel->setHeaderData(c + kMaxUiPeaks, Qt::Horizontal,
                                   formulaExprMapped(flist[c]));
    }
  }

  m_statisModel->setRowCount(n);
  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});
  for (int r = 0; r < n; ++r)
    m_statisModel->setHeaderData(r, Qt::Vertical, formulaExprMapped(flist[r]));
}

void DebugPageWgt::setAnalyzerPeakInfo() {
  std::array<PeakInfo, kMaxUiPeaks> infos{};
  const std::size_t sz = std::min<std::size_t>(m_peakVect.size(), kMaxUiPeaks);
  for (std::size_t i = 0; i < sz; ++i) {
    infos[i] =
        PeakInfo{m_peakVect[int(i)]->m_peakType, m_peakVect[int(i)]->m_startPos,
                 m_peakVect[int(i)]->m_endPos, m_peakVect[int(i)]->m_number};
  }
  m_analyzer.setPeakInfo((sz ? &infos[0] : nullptr), sz);
}

void DebugPageWgt::onFormulaItemChanged(QStandardItem * /*item*/) {
  if (m_loadingFormula)
    return;

  ensureFormulaRowConstraints();
  syncModelsToFormula();
  rebuildCurrentDeviceView();
}

void DebugPageWgt::onFormulaRowsChanged() {
  if (m_loadingFormula)
    return;

  ensureFormulaRowConstraints();
  for (int r = 0; r < m_formulaModel->rowCount(); ++r) {
    auto setIfInvalid = [&](int c, int v) {
      const auto idx = m_formulaModel->index(r, c);
      if (!idx.data(Qt::EditRole).isValid())
        m_formulaModel->setData(idx, v, Qt::EditRole);
    };
    setIfInvalid(0, int(FormulaType::P1OverP2));
    setIfInvalid(1, int(PeakType::PT_C));
    setIfInvalid(2, int(PeakType::PT_T1));
    setIfInvalid(3, int(PeakType::PT_T2));
  }
  syncModelsToFormula();
  rebuildCurrentDeviceView();
  ui->tableViewResult->viewport()->update();
}

void DebugPageWgt::on_cbbCalcType_currentIndexChanged(int index) {
  ui->chartWgt->setPeakAlgor(index);

  setAnalyzerPeakInfo();
  rebuildCurrentDeviceView();
}

void DebugPageWgt::on_cbxIsRemove_stateChanged(int) {
  rebuildCurrentDeviceView();
}

void DebugPageWgt::applyPeakRangesToRawView() {
  QTableView *view = ui->tableViewData; // 原始数据表视图
  if (!view || !view->model())
    return;

  const int cols = view->model()->columnCount();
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

  for (const PeakPtr &p : m_peakVect) {
    if (!p)
      continue;
    // m_startPos / m_endPos 是无符号整型，转 int 并夹紧到列范围
    int L = static_cast<int>(std::min(p->m_startPos, p->m_endPos));
    int R = static_cast<int>(std::max(p->m_startPos, p->m_endPos));
    L = std::max(0, std::min(L, cols - 1));
    R = std::max(0, std::min(R, cols - 1));
    for (int c = L; c <= R; ++c)
      view->setColumnHidden(c, false);
  }
}

bool DebugPageWgt::hasPeakRangeOutsidePointCount(int pointCount) const {
  for (const PeakPtr &peak : m_peakVect) {
    if (!peak)
      continue;
    if (static_cast<int>(peak->m_startPos) > pointCount ||
        static_cast<int>(peak->m_endPos) > pointCount) {
      return true;
    }
  }
  return false;
}

void DebugPageWgt::on_btnEditFormula_clicked() {
  auto index = ui->tableViewFormula->currentIndex();
  if (!index.isValid() && m_formulaModel->rowCount() > 0)
    index = m_formulaModel->index(0, 0);
  if (!index.isValid()) return;
  ui->tableViewFormula->setCurrentIndex(index);
  ui->tableViewFormula->edit(index);
}
