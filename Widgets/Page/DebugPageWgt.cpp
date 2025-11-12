#include "DebugPageWgt.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QScrollBar>
#include <array>
#include <cmath>

#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/SpinBoxDelegate.h"
#include "Settings/DbgCfg.h"
#include "ui_DebugPageWgt.h"

#include "signal.pb.h"

QStringList s_calStrList = {
    "X1",    "X2", "X1/X2", "X2/X1", "X3",    "X1/X3", "X2/X3", "X3/X1",
    "X3/X2", "X4", "X1/X4", "X2/X4", "X3/X4", "X4/X1", "X4/X2", "X4/X3"};

namespace {

// SignalAnalyzer::PeakWindowArray buildPeakWindows(const PeakPtrVect &peakVect)
// {
//   SignalAnalyzer::PeakWindowArray windows{};
//   for (const auto &peak : peakVect) {
//     if (peak.isNull())
//       continue;
//     const auto idx = static_cast<std::size_t>(peak->m_peakType);
//     if (idx >= windows.size())
//       continue;
//     auto &slot = windows[idx];
//     slot.active = true;
//     slot.start = peak->m_startPos;
//     slot.end = peak->m_endPos;
//     slot.width = peak->m_number;
//   }
//   return windows;
// }

std::vector<uint16_t> decodeRawSignal(const QByteArray &rawData) {
  std::vector<uint16_t> samples;
  if (rawData.size() < 4 || (rawData.size() & 1))
    return samples;

  const int sampleCount = rawData.size() / 2 - 2;
  if (sampleCount <= 0)
    return samples;

  samples.resize(static_cast<std::size_t>(sampleCount));
  for (int i = 0; i < sampleCount; ++i) {
    const int byteIdx = (i + 2) * 2;
    const uint16_t value = static_cast<uint16_t>(
        (static_cast<uint16_t>(static_cast<unsigned char>(rawData[byteIdx]))
         << 8) |
        static_cast<uint16_t>(
            static_cast<unsigned char>(rawData[byteIdx + 1])));
    samples[static_cast<std::size_t>(i)] = value;
  }
  return samples;
}

} // namespace

DebugPageWgt::DebugPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::DebugPageWgt) {
  ui->setupUi(this);

  this->initPeak();
  this->initModel();
}

DebugPageWgt::~DebugPageWgt() { delete ui; }

void DebugPageWgt::applyTheme(ThemeMode theme) {
  IPageWidget::applyTheme(theme);
  if (ui && ui->chartWgt)
    ui->chartWgt->applyTheme(theme);
}

void DebugPageWgt::onEnter(EPageModel) {
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &DebugPageWgt::frameReady);

  this->loadConfig();

  std::array<PeakInfo, 4> peakInfo{PeakInfo{PeakType::PT_X1, 0, 50, 20},
                                   PeakInfo{PeakType::PT_X2, 50, 250, 20},
                                   PeakInfo{PeakType::PT_X3, 250, 400, 20},
                                   PeakInfo{PeakType::PT_X4, 400, 600, 20}};
  m_analyzer.setPeakInfo(PeakAlgor::PCM_Area, &peakInfo[0], peakInfo.size());

  // m_analyzer.setPeakWindows(buildPeakWindows(m_peakVect));
  ui->chartWgt->setPeakVect(m_peakVect);
}

bool DebugPageWgt::onLeave(EPageModel) {
  disconnect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
             &DebugPageWgt::frameReady);

  this->saveConfig();

  return true;
}

void DebugPageWgt::save() { this->saveConfig(); }

void DebugPageWgt::loadConfig() {
  DbgCfg cfg;
  cfg::App::instance().read(cfg);

  if ((cfg.m_numberVect.size() != cfg.m_pos1Vect.size() &&
       cfg.m_pos1Vect.size() != cfg.m_pos2Vect.size()) ||
      (cfg.m_numberVect.size() > 4 || cfg.m_numberVect.size() < 2)) {
    for (int i = 0; i < 4; i++) {
      auto peak = QSharedPointer<PeakPo>::create();
      peak->m_startPos = i * 150;
      peak->m_endPos = i * 150 + 150;
      peak->m_number = 20;
      peak->m_peakType = (PeakType)i;
      m_peakVect.append(peak);
    }
    ui->cbbPeak->setCurrentText(QString::number(4));
  } else {
    for (int i = 0; i < cfg.m_numberVect.size(); i++) {
      auto peak = QSharedPointer<PeakPo>::create();
      peak->m_startPos = cfg.m_pos1Vect[i];
      peak->m_endPos = cfg.m_pos2Vect[i];
      peak->m_number = cfg.m_numberVect[i];
      peak->m_peakType = (PeakType)i;
      m_peakVect.append(peak);
    }

    ui->cbbPeak->setCurrentText(QString::number(cfg.m_pos1Vect.size()));
  }

  ui->cbbCalcType->setCurrentIndex(static_cast<int>(cfg.m_peakAlgor));
  ui->cbxIsRemove->setChecked(cfg.m_isRemoveBase);

  for (int i = 0; i < m_peakVect.size(); i++) {
    m_peakModel->setData(m_peakModel->index(i, 0), m_peakVect[i]->m_startPos);
    m_peakModel->setData(m_peakModel->index(i, 1), m_peakVect[i]->m_endPos);
    m_peakModel->setData(m_peakModel->index(i, 2), m_peakVect[i]->m_number);
  }

  for (int i = ui->cbbPeak->currentText().toUInt(); i < 4; i++) {
    ui->tableViewPeak->setRowHidden(i, true);
  }
}

void DebugPageWgt::saveConfig() {
  DbgCfg cfg;
  cfg.m_isRemoveBase = ui->cbxIsRemove->isChecked();
  cfg.m_peakAlgor = static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());

  for (int i = 0; i < ui->cbbPeak->currentText().toInt(); i++) {
    cfg.m_pos1Vect.push_back(m_peakVect[i]->m_startPos);
    cfg.m_pos2Vect.push_back(m_peakVect[i]->m_endPos);
    cfg.m_numberVect.push_back(m_peakVect[i]->m_number);
  }

  cfg::App::instance().write(cfg);
}

void DebugPageWgt::onPeakItemChanged(QStandardItem *item) {
  Q_UNUSED(item)

  int row = item->row();
  if (row >= m_peakVect.size())
    return;

  auto rp = m_peakVect[row];
  switch (item->column()) {
  case 0:
    rp->m_startPos = item->data(Qt::DisplayRole).toInt();
    break;
  case 1:
    rp->m_endPos = item->data(Qt::DisplayRole).toInt();
    break;
  case 2:
    rp->m_number = item->data(Qt::DisplayRole).toInt();
    break;
  default:
    break;
  }
  ui->chartWgt->drawPeakRanges();
}

void DebugPageWgt::onSelectModel(const QItemSelection &selected,
                                 const QItemSelection &deselected) {
  auto *selectionModel = qobject_cast<QItemSelectionModel *>(sender());

  if (selectionModel == ui->tableViewData->selectionModel()) {
    selectionModel = ui->tableViewResult->selectionModel();
  } else {
    selectionModel = ui->tableViewData->selectionModel();
  }

  disconnect(selectionModel, &QItemSelectionModel::selectionChanged, this,
             &DebugPageWgt::onSelectModel);
  for (QModelIndex index : selected.indexes()) {
    QItemSelection itemSelection;
    selectionModel->select(index, QItemSelectionModel::Select |
                                      QItemSelectionModel::Rows);
    // ui->tableViewResult->selectRow(index.row());
  }
  for (QModelIndex index : deselected.indexes()) {
    QItemSelection itemSelection;
    selectionModel->select(index, QItemSelectionModel::Deselect |
                                      QItemSelectionModel::Rows);
    // ui->tableViewResult->selectRow(index.row());
  }
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &DebugPageWgt::onSelectModel);
}

void DebugPageWgt::frameReady(TcpSocket::EventType ev, Instruction instr,
                              QByteArray buf) {

  if (ev == TcpSocket::DE_Timeout) {
    LOG_INFO << "timeout";
    emit changeEnable(true);
    return;
  }

  if (ev == TcpSocket::DE_Received) {

    switch (instr) {
    case Instruction::ContinuousMeasure: {
      fluor::signalRpy rpy;
      if (!rpy.ParseFromArray(buf, static_cast<int>(buf.size()))) {
        QMessageBox::warning(this, tr("警告"), tr("仪器回复错误！"));
        return;
      }

      std::string raw = rpy.data_le();
      m_analyzer.findPeaksCalcResult(
          (uint8_t *)(raw.data() + 2),
          std::min((std::size_t)raw.size(), (std::size_t)2560));

      uint16_t *signal;
      std::size_t signal_size;
      m_analyzer.signalData(signal, signal_size);

      // 原始信号
      std::vector<uint16_t> signalVect;
      signalVect.assign(signal, signal + signal_size);

      QList<QStandardItem *> dataItems;
      for (std::size_t i = 0; i < signalVect.size(); ++i) {
        auto val = signalVect[i];
        auto *item = new QStandardItem();
        item->setData(val, Qt::EditRole);
        dataItems.append(item);
      }
      m_dataModel->appendRow(dataItems);

      // 峰数据
      std::vector<quint16> peakPosVect;
      std::vector<double> resultVect;
      for (int i = 0; i < m_peakVect.size(); i++) {
        peakPosVect.push_back(m_analyzer.peakIndexBy((PeakType)i));
        resultVect.push_back(
            m_analyzer.peakValueBy((PeakType)i, ui->cbxIsRemove->isChecked()));
      }

      // 图表显示
      ui->chartWgt->appendRawData(signalVect, peakPosVect);

    } break;
    default:
      break;
    }
  }

#if 0

  if (instr == Instruction::ContinuousMeasure) {
    ContiMeasRpy rpy;
    if (rpy.jsonFrom(dat)) {
      auto samples = decodeRawSignal(rpy.m_data);
      auto peakView = m_analyzer.findPeaks(
          samples.data(), samples.size(), ui->cbxIsRemove->isChecked());
      m_analyzer.calcPeakResult(
          (PeakAlgor)ui->cbbCalcType->currentIndex());
      auto finalView = m_analyzer.calcFinalResultAll();
      std::vector<double> resultVect(finalView.data,
                                     finalView.data + finalView.size);

      auto rawView = m_analyzer.rawSignalView();
      std::vector<uint16_t> rawVec(rawView.data,
                                   rawView.data + rawView.size);

      // 原始数据缓存用于导出
      m_rawDataVect.append({rawVec, resultVect});

      // 原始数据表格
      QList<QStandardItem *> dataItems;
      for (std::size_t i = 0; i < rawView.size; ++i) {
        auto val = rawView.data[i];
        auto *item = new QStandardItem();
        item->setData(val, Qt::EditRole);
        dataItems.append(item);
      }
      m_dataModel->appendRow(dataItems);

      // 结果表格
      QList<QStandardItem *> resultItems;
      for (auto val : resultVect) {
        auto *item = new QStandardItem();
        item->setData(val, Qt::EditRole);
        resultItems.append(item);
      }
      m_resultModel->appendRow(resultItems);

      // 图表显示
      std::vector<uint16_t> peaksVec(peakView.data,
                                     peakView.data + peakView.size);
      ui->chartWgt->appendRawData(rawVec, peaksVec,
                                  m_analyzer.maxSignal());
    }
  }

#endif

  m_runTimes++;
  if (m_runTimes == ui->sbxCount->value())
    emit changeEnable(true);
}

void DebugPageWgt::initModel() {
  m_dataModel = new QStandardItemModel(0, 600, this);
  m_resultModel = new QStandardItemModel(0, 16, this);
  m_statisModel = new QStandardItemModel(16, 3, this);

  m_resultModel->setHorizontalHeaderLabels(s_calStrList);
  m_statisModel->setVerticalHeaderLabels(s_calStrList);
  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});

  // ui->tableViewData->horizontalHeader()->setSectionResizeMode(
  //     QHeaderView::ResizeToContents);
  // ui->tableViewResult->horizontalHeader()->setSectionResizeMode(
  //     QHeaderView::Stretch);
  ui->tableViewStatis->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  ui->tableViewData->setModel(m_dataModel);
  ui->tableViewResult->setModel(m_resultModel);
  ui->tableViewStatis->setModel(m_statisModel);

  ui->tableViewResult->setItemDelegate(new DoubleSpinBoxDelegate(7));

  DoubleSpinBoxDelegate *delegate;
  ui->tableViewStatis->setItemDelegate(delegate = new DoubleSpinBoxDelegate(7));
  delegate->setRange(0, 65535);

  ui->tableViewResult->verticalHeader()->hide();

  ui->tableViewData->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  ui->tableViewResult->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

  // int columnCount = ui->tableViewData->model()->columnCount();
  // for (int col = 0; col < columnCount; ++col) {
  //   ui->tableViewData->setColumnWidth(col, 40);
  // }
  // columnCount = ui->tableViewResult->model()->columnCount();
  // for (int col = 0; col < columnCount; ++col) {
  //   ui->tableViewResult->setColumnWidth(col, 60);
  // }

  // 同步选中
  auto *selectionModel = ui->tableViewData->selectionModel();
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &DebugPageWgt::onSelectModel);
  selectionModel = ui->tableViewResult->selectionModel();
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &DebugPageWgt::onSelectModel);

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

void DebugPageWgt::on_btnTest_clicked() {
  if (!TcpSocket::instance().isConnection()) {
    QMessageBox::warning(this, tr("警告"),
                         tr("未连接到仪器！请点击右下角红色方块去连接设备"));

    return;
  }

  m_runTimes = 0;
  emit changeEnable(false);

  fluor::signalRqs rqs;
  rqs.set_point(600);
  rqs.set_count(ui->sbxCount->value());
  rqs.set_interval(ui->sbxInterval->value());

  std::string buf;
  buf.resize(rqs.ByteSizeLong());
  if (!rqs.SerializeToArray(buf.data(), static_cast<int>(buf.size()))) {
    QMessageBox::warning(this, tr("警告"), tr("帧错误"));
    return;
  }

  TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure,
                                  QByteArray::fromStdString(buf));

  // ContiMeasRqs rqs;
  // rqs.m_count = 600;
  // rqs.m_times = ui->sbxCount->value();
  // rqs.m_interval = ui->sbxInterval->value();
  // TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure,
  // rqs.toJson());
}

void DebugPageWgt::initPeak() {
  m_peakModel = new QStandardItemModel(4, 3, this);
  m_peakModel->setHeaderData(0, Qt::Vertical, QString("X1"));
  m_peakModel->setHeaderData(1, Qt::Vertical, QString("X2"));
  m_peakModel->setHeaderData(2, Qt::Vertical, QString("X3"));
  m_peakModel->setHeaderData(3, Qt::Vertical, QString("X4"));

  m_peakModel->setHeaderData(0, Qt::Vertical, (int)PeakType::PT_X1,
                             Qt::UserRole);
  m_peakModel->setHeaderData(1, Qt::Vertical, (int)PeakType::PT_X2,
                             Qt::UserRole);
  m_peakModel->setHeaderData(2, Qt::Vertical, (int)PeakType::PT_X3,
                             Qt::UserRole);
  m_peakModel->setHeaderData(3, Qt::Vertical, (int)PeakType::PT_X4,
                             Qt::UserRole);

  m_peakModel->setHeaderData(0, Qt::Horizontal, tr("起点"));
  m_peakModel->setHeaderData(1, Qt::Horizontal, tr("终点"));
  m_peakModel->setHeaderData(2, Qt::Horizontal, tr("取值"));

  // for (int i = 0; i < m_peakModel->rowCount(); i++) {
  //   m_peakModel->setData(m_peakModel->index(i, 0),
  //   m_peakVect[i]->m_startPos); m_peakModel->setData(m_peakModel->index(i,
  //   1), m_peakVect[i]->m_endPos); m_peakModel->setData(m_peakModel->index(i,
  //   2), m_peakVect[i]->m_number);
  // }

  ui->tableViewPeak->setModel(m_peakModel);
  ui->tableViewPeak->setItemDelegate(new SpinBoxDelegate());
  ui->tableViewPeak->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  connect(m_peakModel, &QStandardItemModel::itemChanged, this,
          &DebugPageWgt::onPeakItemChanged, Qt::UniqueConnection);
}

void DebugPageWgt::on_cbbPeak_currentIndexChanged(int index) {
  auto newCount = index + 2;

  int oldCount = m_peakVect.size();

  if (newCount > oldCount) { // 追加
    for (int i = oldCount; i < newCount; ++i) {
      PeakPtr peakPtr;
      if (!m_delPeakVect.isEmpty()) {
        peakPtr = m_delPeakVect.takeLast();
      } else {
        peakPtr = QSharedPointer<PeakPo>::create();
        peakPtr->m_id = -1;
        peakPtr->m_startPos = 0;
        peakPtr->m_endPos = 100;
        peakPtr->m_number = 20;
        peakPtr->m_peakType = static_cast<PeakType>(i);
        // peakPtr->m_itemPtr = itemPtr;
      }
      // 显示行，并把内存数据写到界面
      ui->tableViewPeak->setRowHidden(m_peakVect.size(), false);
      m_peakModel->setData(m_peakModel->index(i, 0), peakPtr->m_startPos);
      m_peakModel->setData(m_peakModel->index(i, 1), peakPtr->m_endPos);
      m_peakModel->setData(m_peakModel->index(i, 2), peakPtr->m_number);
      m_peakVect.append(peakPtr);
    }
  } else if (newCount < oldCount) { // 删除多余
    for (int i = oldCount - 1; i >= newCount; --i) {
      PeakPtr peakPtr = m_peakVect.takeLast();
      m_delPeakVect.append(peakPtr);
      ui->tableViewPeak->setRowHidden(m_peakVect.size(), true);
    }
  }

  // m_analyzer.setPeakWindows(buildPeakWindows(m_peakVect));
  ui->chartWgt->setPeakVect(m_peakVect);
}

void DebugPageWgt::on_btnCalcResult_clicked() {
  const int cols = 16; // X1‥X4
  const int nRowsRes = m_resultModel->rowCount();
  const int nStatCols = 3; // 平均、标准差、CV
  const auto nan = std::numeric_limits<double>::quiet_NaN();

  // 先清空统计表（防止残留）
  for (int r = 0; r < cols; ++r)
    for (int c = 0; c < nStatCols; ++c)
      m_statisModel->setData(m_statisModel->index(r, c), QVariant());

  if (nRowsRes == 0)
    return; // 没数据就退

  for (int col = 0; col < cols; ++col) {
    double sum = 0.0, sumSq = 0.0;
    int cnt = 0;

    // ── 遍历每一行，累加该列数值 ──
    for (int row = 0; row < nRowsRes; ++row) {
      bool ok = false;
      double v =
          m_resultModel->index(row, col).data(Qt::EditRole).toDouble(&ok);
      if (!ok)
        continue; // 无效单元格跳过

      sum += v;
      sumSq += v * v;
      ++cnt;
    }

    // 若整列都空，则置 NaN
    if (cnt == 0) {
      m_statisModel->setData(m_statisModel->index(col, 0), nan);
      m_statisModel->setData(m_statisModel->index(col, 1), nan);
      m_statisModel->setData(m_statisModel->index(col, 2), nan);
      continue;
    }

    const double mean = sum / cnt;
    double var = 0.0; // 方差
    if (cnt > 1)
      var = (sumSq - sum * sum / cnt) / (cnt - 1); // 无偏估计
    const double sd = std::sqrt(std::max(0.0, var));
    const double cv = (mean != 0.0) ? sd / mean : nan; // 变异系数

    m_statisModel->setData(m_statisModel->index(col, 0),
                           QString::number(mean, 'f', 5));
    m_statisModel->setData(m_statisModel->index(col, 1),
                           QString::number(sd, 'f', 5));
    m_statisModel->setData(m_statisModel->index(col, 2),
                           QString::number(cv, 'f', 5));
  }
}

void DebugPageWgt::on_btnDelRows_clicked() {
  auto rst =
      QMessageBox::question(this, tr(""), tr("你真的要删除选中行的数据吗?"));
  if (rst == QMessageBox::No)
    return;

  auto selIdxs = ui->tableViewData->selectionModel()->selectedIndexes();
  // 提取并去重所有选中的行号，按从大到小排序
  QSet<int> rowsSet;
  for (const auto &idx : selIdxs) {
    rowsSet.insert(idx.row());
  }
  QList<int> rows = rowsSet.values();
  std::sort(rows.begin(), rows.end(), std::greater<int>()); // 降序排列

  // 按逆序删除，避免行号变化影响
  for (auto row : rows) {
    // 确保行号有效
    if (row < 0 || row >= m_dataModel->rowCount())
      continue;

    // 移除表格、图表视图
    m_dataModel->removeRow(row);
    m_resultModel->removeRow(row);
    ui->chartWgt->removeOneRawData(row);
  }
}

void DebugPageWgt::on_btnClearAll_clicked() {
  auto rst = QMessageBox::question(this, tr(""),
                                   tr("你真的要删除当前表格的全部数据吗?"));
  if (rst == QMessageBox::No)
    return;

  // 移除表格图表视图
  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  // m_statisModel->removeRows(0, m_statisModel->rowCount());
  ui->chartWgt->removeAllRawData();
}

void DebugPageWgt::on_btnExport_clicked() {
  if (m_rawDataVect.size() == 0) {
    QMessageBox::warning(this, tr("提示"), tr("当前没有数据可以导出！"));
    return;
  }

  auto fileName = QFileDialog::getSaveFileName(
      this, QDir::homePath(), "fluor_debug_table.csv", "*.csv");
  if (fileName.isEmpty())
    return;

  // ItemPtr ptr = DataSrv::instance().itemPtr();

  SignalAnalyzer analyzer;
  // analyzer.setPeakWindows(buildPeakWindows(m_peakVect));

  QString tableStr;
  tableStr += QString("%1").arg(tr("原始数据,,"));
  tableStr.append(QString(m_rawDataVect.first().first.size(), ','));
  tableStr += s_calStrList.join(",");
  tableStr += "\n,";

  for (auto rawData : m_rawDataVect) {
    for (auto raw : rawData.first) {
      tableStr += QString::number(raw);
      tableStr += ",";
    }
    tableStr += ",";
    for (auto rst : rawData.second) {
      tableStr += QString::number(rst);
      tableStr += ",";
    }

    tableStr.chop(1);
    tableStr += "\n,";
  }
  tableStr.chop(1);

  // QStringList resultLabelList{"--", "X1", "X2", "X3", "X4"};
  // for (auto siPtr : ptr->m_subItemPtrVect) {
  //   resultLabelList[0] = s_calStrHash[siPtr->m_calcType];

  //   for (auto stPtr : ptr->m_sampTypePtrVect) {
  //     const QString key = rawDataIndex(siPtr->m_id, stPtr->m_id);
  //     if (!m_rawDataMap.contains(key)) continue;

  //     tableStr += QString("%1-%2\n%3\n,")
  //                     .arg(siPtr->m_name)
  //                     .arg(enumToUiString(stPtr->m_sampType))
  //                     .arg(tr("原始数据"));

  //     // 原始数据
  //     QVector<std::vector<double>> resultVectVect;
  //     for (auto rdPtr : m_rawDataMap[key]) {
  //       auto peakVect = analyzer.findPeaks(rdPtr->m_rawData);
  //       auto resultVect = m_analyzer.calcPeakResult(ptr->m_peakAlgor);
  //       resultVect.insert(resultVect.begin(),
  //                         m_analyzer.calcFinalResult(siPtr->m_calcType));
  //       QStringList parts;
  //       parts.reserve(static_cast<int>(peakVect.size()));
  //       LOG_DEBUG << peakVect.size();
  //       for (auto n : analyzer.rawSignal()) {
  //         parts << QString::number(n);
  //       }
  //       tableStr += parts.join(",");
  //       tableStr += "\n,";
  //       resultVectVect.append(std::move(resultVect));
  //     }
  //     tableStr.chop(1);

  //     // 计算结果
  //     tableStr += tr("计算结果\n,");
  //     tableStr += resultLabelList.join(",");
  //     tableStr += "\n,";
  //     for (auto resultVect : resultVectVect) {
  //       for (auto result : resultVect) {
  //         tableStr += QString::number(result);
  //         tableStr += ",";
  //       }
  //       tableStr.chop(1);
  //       tableStr += "\n,";
  //     }
  //     // tableStr.chop(1);
  //     tableStr += "\n";
  //   }
  // }

  QFile file(fileName);
  if (file.open(QIODevice::WriteOnly)) {
    file.write(tableStr.toUtf8());
  }
  file.close();
}
