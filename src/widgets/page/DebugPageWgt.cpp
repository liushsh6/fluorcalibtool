#include "DebugPageWgt.h"

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QHeaderView>
#include <QMessageBox>
#include <QSaveFile>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTextStream>
#include <algorithm>
#include <array>
#include <cmath>

#include "middle/delegate/ComboBoxDelegate.h"
#include "middle/delegate/DoubleSpinBoxDelegate.h"
#include "middle/delegate/SpinBoxDelegate.h"
#include "public/network/DeviceServer.h"
#include "settings/DbgCfg.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "ui_DebugPageWgt.h"

namespace {
constexpr int kMaxUiPeaks = 4;     // UI 至多4个峰窗口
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

  // 2) 峰窗口装载：数量限定 2~4
  const int n1 = int(cfg.m_pos1Vect.size());
  const int n2 = int(cfg.m_pos2Vect.size());
  const int n3 = int(cfg.m_numberVect.size());
  const bool lenOk = (n1 == n2) && (n2 == n3);
  int peakCount = lenOk ? n1 : 0;
  if (peakCount < 2 || peakCount > kMaxUiPeaks)
    peakCount = 0;

  if (peakCount == 0) {
    peakCount = kMaxUiPeaks; // 缺省4段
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

void DebugPageWgt::onPeakItemChanged(QStandardItem *item) {
  if (!item)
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
  const PeakAlgor algo =
      static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());
  const bool removeBL = ui->cbxIsRemove->isChecked();

  if (!m_analyzer.findPeaksPos(raw.data(), raw.size())) {
    if (errorMessage)
      *errorMessage = tr("峰位计算失败");
    return false;
  }
  if (!m_analyzer.calcPeaksResult(algo, removeBL)) {
    if (errorMessage)
      *errorMessage = tr("峰结果计算失败");
    return false;
  }

  uint16_t *signal = nullptr;
  std::size_t signalSize = 0;
  m_analyzer.signalData(signal, signalSize);
  if (!signal || signalSize == 0) {
    if (errorMessage)
      *errorMessage = tr("数据长度异常");
    return false;
  }

  row.displaySignal.assign(signal, signal + signalSize);

  row.peakPos.reserve(m_peakVect.size());
  for (const auto &peak : m_peakVect) {
    if (peak) row.peakPos.append(qMakePair(peak->m_peakType,
        static_cast<quint16>(m_analyzer.peakIndexBy(peak->m_peakType))));
  }

  row.resultCells << QString::number(
      static_cast<double>(m_analyzer.baselineValue()), 'f', 7);
  const auto flist = currentFormulaList();
  for (const auto &fc : flist) {
    const double v = m_analyzer.calcFinalResult(fc.p1, fc.p2, fc.p3, fc.type);
    row.resultCells << QString::number(v, 'f', 7);
  }

  return true;
}

void DebugPageWgt::appendComputedRowToView(const ComputedSignalRow &row) {
  QList<QStandardItem *> dataItems;
  dataItems.reserve(static_cast<int>(row.displaySignal.size()));
  for (uint16_t v : row.displaySignal) {
    auto *it = new QStandardItem();
    it->setData(v, Qt::EditRole);
    dataItems.append(it);
  }
  if (m_dataModel->columnCount() < dataItems.size())
    m_dataModel->setColumnCount(dataItems.size());
  m_dataModel->appendRow(dataItems);
  applyPeakRangesToRawView();

  ui->chartWgt->appendRawData(row.displaySignal, row.peakPos,
                              ui->cbxIsRemove->isChecked());

  QList<QStandardItem *> resultItems;
  resultItems.reserve(row.resultCells.size());
  for (const QString &cell : row.resultCells) {
    auto *it = new QStandardItem();
    it->setData(cell, Qt::EditRole);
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
  static auto writeCsvRow = [](QTextStream &ts, const QStringList &cells) {
    for (int i = 0; i < cells.size(); ++i) {
      QString s = cells[i];
      s.replace('"', "\"\"");
      ts << '"' << s << '"';
      ts << (i + 1 == cells.size() ? '\n' : ',');
    }
  };

  QVector<ComputedSignalRow> computedRows;
  computedRows.reserve(deviceData.rawSignals.size());
  for (const auto &raw : deviceData.rawSignals) {
    ComputedSignalRow row;
    if (computeSignalRow(raw, row))
      computedRows.append(row);
  }

  if (computedRows.isEmpty()) {
    if (errorMessage)
      *errorMessage = tr("当前没有数据可以导出！");
    return false;
  }

  QSaveFile f(filePath);
  if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    if (errorMessage)
      *errorMessage = tr("无法写入文件");
    return false;
  }

  QTextStream ts(&f);
  ts.setCodec("UTF-8");

  writeCsvRow(ts, {tr("原始数据")});
  QStringList rawHeader;
  rawHeader << tr("测次\\点位");
  int maxPointCount = 0;
  for (const auto &row : computedRows)
    maxPointCount =
        std::max(maxPointCount, static_cast<int>(row.displaySignal.size()));
  for (int c = 0; c < maxPointCount; ++c)
    rawHeader << QString::number(c);
  writeCsvRow(ts, rawHeader);

  for (int r = 0; r < computedRows.size(); ++r) {
    QStringList row;
    row << QString::number(r + 1);
    for (int c = 0; c < maxPointCount; ++c) {
      if (c < static_cast<int>(computedRows[r].displaySignal.size()))
        row << QString::number(
            computedRows[r].displaySignal[static_cast<size_t>(c)]);
      else
        row << QString();
    }
    writeCsvRow(ts, row);
  }
  ts << '\n';

  QVector<QStringList> resultRows;
  resultRows.reserve(computedRows.size());
  for (const auto &row : computedRows)
    resultRows.append(row.resultCells);

  QStringList resultHeader;
  resultHeader << QStringLiteral("B");
  const auto flist = currentFormulaList();
  for (const auto &fc : flist)
    resultHeader << formulaExprMapped(fc);

  writeCsvRow(ts, {tr("结果")});
  writeCsvRow(ts, resultHeader);
  for (const QStringList &row : resultRows)
    writeCsvRow(ts, row);
  ts << '\n';

  const int nFormulas = std::max(0, resultHeader.size() - 1);
  if (nFormulas > 0 && !resultRows.isEmpty()) {
    writeCsvRow(ts, {tr("统计结果")});
    writeCsvRow(ts, {tr("公式"), tr("平均值"), tr("标准差"), tr("变异系数")});
    for (int c = 0; c < nFormulas; ++c) {
      const int resCol = c + 1;
      double sum = 0.0, sumSq = 0.0;
      int cnt = 0;
      for (const QStringList &resultRow : resultRows) {
        bool ok = false;
        const double v = resultRow.value(resCol).toDouble(&ok);
        if (!ok)
          continue;
        sum += v;
        sumSq += v * v;
        ++cnt;
      }

      const double mean = (cnt ? sum / cnt : 0.0);
      double sd = 0.0;
      QString sdText = QStringLiteral("N/A");
      QString cvText = QStringLiteral("N/A");
      if (cnt > 1) {
        const double var = (sumSq - sum * sum / cnt) / (cnt - 1);
        sd = std::sqrt(std::max(0.0, var));
        sdText = QString::number(sd, 'f', 5);
        const double cv = (std::abs(mean) > 1e-12) ? (sd / mean) : 0.0;
        cvText = QString::number(cv, 'f', 5);
      }
      writeCsvRow(ts, {resultHeader.value(resCol),
                       QString::number(mean, 'f', 5), sdText, cvText});
    }
  }

  if (!f.commit()) {
    if (errorMessage)
      *errorMessage = tr("保存失败");
    return false;
  }

  return true;
}

void DebugPageWgt::initModel() {
  m_dataModel = new QStandardItemModel(0, kDefaultPoint, this);
  m_resultModel = new QStandardItemModel(0, 1, this);
  m_statisModel = new QStandardItemModel(0, 3, this);

  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});

  m_resultModel->setHorizontalHeaderLabels({"B"});

  ui->tableViewData->setModel(m_dataModel);
  ui->tableViewResult->setModel(m_resultModel);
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

  // P1/P2/P3 下拉（C/T1/T2/T3）
  QMap<QVariant, QString> pMap;
  pMap[int(PeakType::PT_C)] = "C";
  pMap[int(PeakType::PT_T1)] = "T1";
  pMap[int(PeakType::PT_T2)] = "T2";
  pMap[int(PeakType::PT_T3)] = "T3";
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

  m_peakModel->setHeaderData(0, Qt::Vertical, (int)PeakType::PT_C,
                             Qt::UserRole);
  m_peakModel->setHeaderData(1, Qt::Vertical, (int)PeakType::PT_T1,
                             Qt::UserRole);
  m_peakModel->setHeaderData(2, Qt::Vertical, (int)PeakType::PT_T2,
                             Qt::UserRole);
  m_peakModel->setHeaderData(3, Qt::Vertical, (int)PeakType::PT_T3,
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
}

void DebugPageWgt::on_btnCalcResult_clicked() { recomputeStatistics(); }

void DebugPageWgt::recomputeStatistics() {
  static auto setStatisticCell = [&](int row, int column, const QString &text) {
    const QModelIndex index = m_statisModel->index(row, column);
    m_statisModel->setData(index, text, Qt::EditRole);
    m_statisModel->setData(index, text, Qt::ToolTipRole);
  };

  const int nFormulas = std::max(0, m_resultModel->columnCount() - 1);
  const int nRows = m_resultModel->rowCount();
  m_statisModel->removeRows(0, m_statisModel->rowCount());
  if (nFormulas == 0 || nRows == 0)
    return;

  m_statisModel->setRowCount(nFormulas);
  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});

  const auto flist = currentFormulaList();
  for (int c = 0; c < nFormulas; ++c) {
    if (c < flist.size())
      m_statisModel->setHeaderData(c, Qt::Vertical,
                                   formulaExprMapped(flist[c]));

    const int resCol = c + 1; // 跳过本底列
    double sum = 0.0, sumSq = 0.0;
    int cnt = 0;
    for (int r = 0; r < nRows; ++r) {
      bool ok = false;
      const double v =
          m_resultModel->index(r, resCol).data(Qt::EditRole).toDouble(&ok);
      if (!ok)
        continue;
      sum += v;
      sumSq += v * v;
      ++cnt;
    }
    const double mean = (cnt ? sum / cnt : 0.0);
    double sd = 0.0;
    QString sdText = QStringLiteral("N/A");
    QString cvText = QStringLiteral("N/A");
    if (cnt > 1) {
      const double var = (sumSq - sum * sum / cnt) / (cnt - 1);
      sd = std::sqrt(std::max(0.0, var));
      sdText = QString::number(sd, 'f', 5);
      const double cv = (std::abs(mean) > 1e-12) ? (sd / mean) : 0.0;
      cvText = QString::number(cv, 'f', 5);
    }

    setStatisticCell(c, 0, QString::number(mean, 'f', 5));
    setStatisticCell(c, 1, sdText);
    setStatisticCell(c, 2, cvText);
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

void DebugPageWgt::on_btnExport_clicked() {
  if (m_deviceDataBySerial.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("当前没有数据可以导出！"));
    return;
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

  recomputeStatistics();

  const QString dirPath =
      QFileDialog::getExistingDirectory(this, tr("导出"), QDir::homePath());
  if (dirPath.isEmpty())
    return;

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
    QString errorMessage;
    if (!writeDeviceCsv(dir.filePath(fileName), deviceData, &errorMessage))
      failedFiles << QStringLiteral("%1: %2").arg(fileName, errorMessage);
  }

  if (!failedFiles.isEmpty()) {
    QMessageBox::warning(this, tr("提示"),
                         tr("部分文件导出失败：\n%1")
                             .arg(failedFiles.join(QStringLiteral("\n"))));
  }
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

  m_resultModel->setColumnCount(n + 1);
  for (int c = 0; c < n; ++c) {
    if (flist[c].type == FormulaType::P1OverP1PlusP2PlusP3) {
      updateResultHeaderLabel(c + 1, formulaExprMapped(flist[c]), true);
    } else {
      m_resultModel->setHeaderData(c + 1, Qt::Horizontal,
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
