#include "DebugPageWgt.h"

#include <QFileDialog>
#include <QHeaderView>
#include <QMessageBox>
#include <QSaveFile>
#include <QScrollBar>
#include <QTextStream>
#include <array>
#include <cmath>

#include "Middle/Delegate/ComboBoxDelegate.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/SpinBoxDelegate.h"
#include "Settings/DbgCfg.h"
#include "ui_DebugPageWgt.h"

#include "signal.pb.h"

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
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &DebugPageWgt::frameReady);

  loadConfig();

  setAnalyzerPeakInfo();
  ui->chartWgt->setPeakVect(m_peakVect);
  applyPeakRangesToRawView();
}

bool DebugPageWgt::onLeave(EPageModel) {
  disconnect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
             &DebugPageWgt::frameReady);
  saveConfig();
  return true;
}

void DebugPageWgt::save() { saveConfig(); }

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
      // 缺省：P1/P2（X1,X2, X3）
      auto mk = [](QVariant v) {
        auto *it = new QStandardItem();
        it->setData(v, Qt::EditRole);
        return it;
      };
      QList<QStandardItem *> row;
      row << mk(int(FormulaType::P1OverP2)) << mk(int(PeakType::PT_X1))
          << mk(int(PeakType::PT_X2)) << mk(int(PeakType::PT_X3));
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
  ui->chartWgt->drawPeakRanges();
  applyPeakRangesToRawView();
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

void DebugPageWgt::frameReady(TcpSocket::EventType ev, Instruction instr,
                              QByteArray buf) {
  auto finishOneFrame = [&]() {
    m_runTimes++;
    if (m_runTimes >= ui->sbxCount->value()) {
      emit changeEnable(true);
    }
  };

  if (ev == TcpSocket::DE_Timeout) {
    LOG_INFO << "timeout";
    finishOneFrame();
    return;
  }

  if (ev == TcpSocket::DE_Received) {
    switch (instr) {
    case Instruction::ContinuousMeasure: {
      fluor::signalRpy rpy;
      if (!rpy.ParseFromArray(buf.constData(), buf.size())) {
        finishOneFrame();
        QMessageBox::warning(this, tr("警告"), tr("仪器回复错误！"));
        return;
      }

      // —— 关键修复：严格处理 data_le() 的前导偏移与长度 ——
      const std::string raw = rpy.data_le();
      const size_t rawSize = raw.size();
      const size_t offset = (rawSize >= 2) ? 2 : 0; // 若协议含2字节长度/保留
      if (rawSize <= offset) {
        finishOneFrame();
        QMessageBox::warning(this, tr("警告"), tr("数据长度异常"));
        return;
      }
      const size_t nbytes = std::min(rawSize - offset, kMaxRawBytes);

      // 1) 解码为 16bit 原始信号（按旧协议：高字节在前）
      const size_t sampleCount = nbytes / 2;
      std::vector<uint16_t> rawSignal(sampleCount);
      for (size_t i = 0; i < sampleCount; ++i) {
        const uint8_t hi = static_cast<uint8_t>(raw[offset + i * 2]);
        const uint8_t lo = static_cast<uint8_t>(raw[offset + i * 2 + 1]);
        rawSignal[i] =
            static_cast<uint16_t>((uint16_t(hi) << 8) | uint16_t(lo));
      }

      // 2) analyzer：找峰 + 计算峰结果
      setAnalyzerPeakInfo();
      const PeakAlgor algo =
          static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());
      const bool removeBL = ui->cbxIsRemove->isChecked();

      if (!m_analyzer.findPeaksPos(rawSignal.data(), rawSignal.size())) {
        finishOneFrame();
        QMessageBox::warning(this, tr("警告"), tr("峰位计算失败"));
        return;
      }
      if (!m_analyzer.calcPeaksResult(algo, removeBL)) {
        finishOneFrame();
        QMessageBox::warning(this, tr("警告"), tr("峰结果计算失败"));
        return;
      }

      // 3) 取回“用于显示的信号”（已受 removeBaseline 影响）
      uint16_t *signal = nullptr;
      std::size_t signal_size = 0;
      m_analyzer.signalData(signal, signal_size);
      std::vector<uint16_t> signalVect(signal, signal + signal_size);

      // 原始数据表
      QList<QStandardItem *> dataItems;
      dataItems.reserve(int(signalVect.size()));
      for (uint16_t v : signalVect) {
        auto *it = new QStandardItem();
        it->setData(v, Qt::EditRole);
        dataItems.append(it);
      }
      if (m_dataModel->columnCount() < dataItems.size())
        m_dataModel->setColumnCount(dataItems.size());
      m_dataModel->appendRow(dataItems);
      applyPeakRangesToRawView();

      // 峰位置 & 曲线
      std::vector<quint16> peakPosVect;
      peakPosVect.reserve(m_peakVect.size());
      for (int i = 0; i < m_peakVect.size(); ++i)
        peakPosVect.push_back(static_cast<quint16>(
            m_analyzer.peakIndexBy(static_cast<PeakType>(i))));
      ui->chartWgt->appendRawData(signalVect, peakPosVect, removeBL);

      // 缓存“原始信号” + 结果一行（原始信号用 rawSignal）
      m_allRawSignals.push_back(rawSignal);
      auto items = computeOneRow(rawSignal);
      m_resultModel->appendRow(items);

      // 兼容旧导出
      std::vector<double> lastResults;
      lastResults.reserve(items.size());
      for (auto *it : items)
        lastResults.push_back(it->data(Qt::EditRole).toString().toDouble());
      m_rawDataVect.append({rawSignal, lastResults});

    } break;
    default:
      break;
    }
  }

  m_runTimes++;
  if (m_runTimes == ui->sbxCount->value())
    finishOneFrame();
}

void DebugPageWgt::initModel() {
  m_dataModel = new QStandardItemModel(0, kDefaultPoint, this);
  m_resultModel = new QStandardItemModel(1, 1, this);
  m_statisModel = new QStandardItemModel(1, 3, this);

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

  // P1/P2/P3 下拉（X1~X4）
  QMap<QVariant, QString> pMap;
  pMap[int(PeakType::PT_X1)] = "X1";
  pMap[int(PeakType::PT_X2)] = "X2";
  pMap[int(PeakType::PT_X3)] = "X3";
  pMap[int(PeakType::PT_X4)] = "X4";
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
    row << mk(int(FormulaType::P1OverP2)) << mk(int(PeakType::PT_X1))
        << mk(int(PeakType::PT_X2)) << mk(int(PeakType::PT_X3));
    m_formulaModel->appendRow(row);
  }
  ensureFormulaRowConstraints();
  syncModelsToFormula();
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
  rqs.set_point(kDefaultPoint);
  rqs.set_count(ui->sbxCount->value());
  rqs.set_interval(ui->sbxInterval->value());

  std::string out;
  out.resize(rqs.ByteSizeLong());
  if (!rqs.SerializeToArray(out.data(), static_cast<int>(out.size()))) {
    emit changeEnable(true);
    QMessageBox::warning(this, tr("警告"), tr("帧错误"));
    return;
  }

  if (!TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure,
                                       QByteArray::fromStdString(out))) {
    emit changeEnable(true);
    return;
  }
}

void DebugPageWgt::initPeak() {
  m_peakModel = new QStandardItemModel(kMaxUiPeaks, 3, this);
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

  ui->tableViewPeak->setModel(m_peakModel);
  ui->tableViewPeak->setItemDelegate(new SpinBoxDelegate());
  ui->tableViewPeak->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  // evenFill(ui->tableViewPeak);

  connect(m_peakModel, &QStandardItemModel::itemChanged, this,
          &DebugPageWgt::onPeakItemChanged, Qt::UniqueConnection);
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
  recomputeAllResults();
  applyPeakRangesToRawView();
}

void DebugPageWgt::on_btnCalcResult_clicked() { recomputeStatistics(); }

void DebugPageWgt::recomputeStatistics() {
  const int nFormulas = std::max(0, m_resultModel->columnCount() - 1);
  const int nRows = m_resultModel->rowCount();
  if (nFormulas == 0 || nRows == 0)
    return;

  m_statisModel->setRowCount(nFormulas);
  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});

  for (int c = 0; c < nFormulas; ++c) {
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
    if (cnt > 1) {
      const double var = (sumSq - sum * sum / cnt) / (cnt - 1);
      sd = std::sqrt(std::max(0.0, var));
    }
    const double cv = (std::abs(mean) > 1e-12) ? (sd / mean) : 0.0;

    m_statisModel->setData(m_statisModel->index(c, 0),
                           QString::number(mean, 'f', 5));
    m_statisModel->setData(m_statisModel->index(c, 1),
                           QString::number(sd, 'f', 5));
    m_statisModel->setData(m_statisModel->index(c, 2),
                           QString::number(cv, 'f', 5));
  }
}

void DebugPageWgt::on_btnDelRows_clicked() {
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
    if (row < 0 || row >= m_dataModel->rowCount())
      continue;
    m_dataModel->removeRow(row);
    m_resultModel->removeRow(row);
    ui->chartWgt->removeOneRawData(row);
    if (row >= 0 && row < m_allRawSignals.size())
      m_allRawSignals.removeAt(row);
    if (row >= 0 && row < m_rawDataVect.size())
      m_rawDataVect.removeAt(row);
  }

  recomputeStatistics();
}

void DebugPageWgt::on_btnClearAll_clicked() {
  if (QMessageBox::question(this, tr(""),
                            tr("你真的要删除当前表格的全部数据吗?")) ==
      QMessageBox::No)
    return;

  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  m_statisModel->removeRows(0, m_statisModel->rowCount());
  ui->chartWgt->removeAllRawData();
  m_allRawSignals.clear();
  m_rawDataVect.clear();
}

void DebugPageWgt::on_btnExport_clicked() {
  // 允许只导出已有部分，但三块都尝试输出
  if (m_dataModel->rowCount() == 0 && m_resultModel->rowCount() == 0 &&
      m_statisModel->rowCount() == 0) {
    QMessageBox::warning(this, tr("提示"), tr("当前没有数据可以导出！"));
    return;
  }

  // 先确保统计是最新的
  recomputeStatistics();

  const QString fileName = QFileDialog::getSaveFileName(
      this, tr("导出"), QDir::homePath() + "/fluor_debug_table.csv", "*.csv");
  if (fileName.isEmpty())
    return;

  QSaveFile f(fileName);
  if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    QMessageBox::warning(this, tr("提示"), tr("无法写入文件"));
    return;
  }
  QTextStream ts(&f);
  ts.setCodec("UTF-8");

  auto writeCsvRow = [&](const QStringList &cells) {
    for (int i = 0; i < cells.size(); ++i) {
      QString s = cells[i];
      s.replace('"', "\"\""); // CSV 转义 "
      ts << '"' << s << '"';
      ts << (i + 1 == cells.size() ? '\n' : ',');
    }
  };

  // ===================== 1) 原始数据 =====================
  if (m_dataModel->rowCount() > 0) {
    writeCsvRow({tr("原始数据")});
    // 表头：测次/点位0..N-1
    QStringList rawHeader;
    rawHeader << tr("测次\\点位");
    for (int c = 0; c < m_dataModel->columnCount(); ++c)
      rawHeader << QString::number(c);
    writeCsvRow(rawHeader);

    for (int r = 0; r < m_dataModel->rowCount(); ++r) {
      QStringList row;
      row << QString::number(r + 1); // 测次序号
      for (int c = 0; c < m_dataModel->columnCount(); ++c)
        row << m_dataModel->index(r, c).data(Qt::EditRole).toString();
      writeCsvRow(row);
    }
    ts << '\n';
  }

  // ===================== 2) 结果 =====================
  if (m_resultModel->rowCount() > 0 || m_resultModel->columnCount() > 0) {
    writeCsvRow({tr("结果")});
    // 表头：各公式名字（来自 m_resultModel 水平表头）
    QStringList resHeader;
    for (int c = 0; c < m_resultModel->columnCount(); ++c)
      resHeader << m_resultModel->headerData(c, Qt::Horizontal).toString();
    writeCsvRow(resHeader);

    for (int r = 0; r < m_resultModel->rowCount(); ++r) {
      QStringList row;
      for (int c = 0; c < m_resultModel->columnCount(); ++c)
        row << m_resultModel->index(r, c).data(Qt::EditRole).toString();
      writeCsvRow(row);
    }
    ts << '\n';
  }

  // ===================== 3) 统计结果 =====================
  if (m_statisModel->rowCount() > 0) {
    writeCsvRow({tr("统计结果")});
    // 表头："公式", 平均值, 标准差, 变异系数（来自水平表头）
    QStringList stHeader;
    stHeader << tr("公式");
    for (int c = 0; c < m_statisModel->columnCount(); ++c)
      stHeader << m_statisModel->headerData(c, Qt::Horizontal).toString();
    writeCsvRow(stHeader);

    for (int r = 0; r < m_statisModel->rowCount(); ++r) {
      // 竖直表头已被设置为公式名
      QStringList row;
      row << m_statisModel->headerData(r, Qt::Vertical).toString();
      for (int c = 0; c < m_statisModel->columnCount(); ++c)
        row << m_statisModel->index(r, c).data(Qt::EditRole).toString();
      writeCsvRow(row);
    }
  }

  if (!f.commit())
    QMessageBox::warning(this, tr("提示"), tr("保存失败"));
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
  rowItems << mk(int(FormulaType::P1OverP2)) << mk(int(PeakType::PT_X1))
           << mk(int(PeakType::PT_X2)) << mk(int(PeakType::PT_X3));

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
    row << mk(int(FormulaType::P1OverP2)) << mk(int(PeakType::PT_X1))
        << mk(int(PeakType::PT_X2)) << mk(int(PeakType::PT_X3));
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
  case PeakType::PT_X1:
    return "X1";
  case PeakType::PT_X2:
    return "X2";
  case PeakType::PT_X3:
    return "X3";
  case PeakType::PT_X4:
    return "X4";
  default:
    return "X?";
  }
}

QString DebugPageWgt::formulaExprMapped(const FormulaCfg &fc) const {
  QString s = formulaExpr(fc.type); // 例如 "P1/(P2+P3)"
  s.replace("P1", peakShortName(fc.p1));
  s.replace("P2", peakShortName(fc.p2));
  s.replace("P3", peakShortName(fc.p3));
  return s; // 例如 "X1/(X2+X3)"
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

QList<QStandardItem *>
DebugPageWgt::computeOneRow(const std::vector<uint16_t> &raw) {
  QList<QStandardItem *> items;
  if (raw.empty())
    return items;

  setAnalyzerPeakInfo();

  const PeakAlgor algo =
      static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());
  const bool removeBL = ui->cbxIsRemove->isChecked();

  // 1) 找峰位置
  if (!m_analyzer.findPeaksPos(raw.data(), raw.size()))
    return items;

  // 2) 计算各峰结果（是否去本底由 UI 控制）
  if (!m_analyzer.calcPeaksResult(algo, removeBL))
    return items;

  // 3) 根据当前公式表，算出一行结果（前置本底 B）
  const auto flist = currentFormulaList();
  items.reserve(flist.size() + 1);

  auto makeItem = [](double v) {
    auto *it = new QStandardItem();
    it->setData(QString::number(v, 'f', 7), Qt::EditRole);
    return it;
  };

  items.push_back(makeItem(static_cast<double>(m_analyzer.baselineValue())));
  for (const auto &fc : flist) {
    const double v = m_analyzer.calcFinalResult(fc.p1, fc.p2, fc.p3, fc.type);
    items.push_back(makeItem(v));
  }
  return items;
}

void DebugPageWgt::recomputeAllResults() {
  m_resultModel->removeRows(0, m_resultModel->rowCount());

  const auto flist = currentFormulaList();
  const PeakAlgor algo =
      static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());
  const bool removeBL = ui->cbxIsRemove->isChecked();

  auto addRowByRaw = [&](const std::vector<uint16_t> &raw) {
    if (raw.empty())
      return;

    setAnalyzerPeakInfo();

    if (!m_analyzer.findPeaksPos(raw.data(), raw.size()))
      return;
    if (!m_analyzer.calcPeaksResult(algo, removeBL))
      return;

    QList<QStandardItem *> items;
    items.reserve(flist.size() + 1);
    auto makeItem = [](double v) {
      auto *it = new QStandardItem();
      it->setData(QString::number(v, 'f', 7), Qt::EditRole);
      return it;
    };

    items.push_back(makeItem(static_cast<double>(m_analyzer.baselineValue())));
    for (const auto &fc : flist) {
      const double v = m_analyzer.calcFinalResult(fc.p1, fc.p2, fc.p3, fc.type);
      items.push_back(makeItem(v));
    }
    m_resultModel->appendRow(items);
  };

  if (!m_allRawSignals.isEmpty()) {
    for (const auto &raw : m_allRawSignals)
      addRowByRaw(raw);
  } else {
    for (const auto &pr : m_rawDataVect)
      addRowByRaw(pr.first);
  }

  recomputeStatistics();
}

void DebugPageWgt::onFormulaItemChanged(QStandardItem * /*item*/) {
  if (m_loadingFormula)
    return;

  ensureFormulaRowConstraints();
  syncModelsToFormula();
  recomputeAllResults();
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
    setIfInvalid(1, int(PeakType::PT_X1));
    setIfInvalid(2, int(PeakType::PT_X2));
    setIfInvalid(3, int(PeakType::PT_X3));
  }
  syncModelsToFormula();
  recomputeAllResults();
  ui->tableViewResult->viewport()->update();
}

void DebugPageWgt::on_cbbCalcType_currentIndexChanged(int index) {
  ui->chartWgt->setPeakAlgor(index);

  setAnalyzerPeakInfo();
  recomputeAllResults();
}

void DebugPageWgt::on_cbxIsRemove_stateChanged(int) {
  const bool removeBL = ui->cbxIsRemove->isChecked();
  rebuildRawViewAndChartByRemoveBL(removeBL);
  recomputeAllResults();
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

// 按“去本底”重建 m_dataModel + 图表
void DebugPageWgt::rebuildRawViewAndChartByRemoveBL(bool removeBL) {

  if (!m_dataModel || !ui || !ui->chartWgt)
    return;

  // 清空原始表与图表
  {
    QSignalBlocker blk(m_dataModel);
    m_dataModel->removeRows(0, m_dataModel->rowCount());
  }
  ui->chartWgt->removeAllRawData();

  const PeakAlgor algo =
      static_cast<PeakAlgor>(ui->cbbCalcType->currentIndex());

  auto addOneRow = [&](const std::vector<uint16_t> &raw) {
    if (raw.empty())
      return;

    // 1) 用 analyzer 重新计算（峰位 + 去本底）
    setAnalyzerPeakInfo();
    if (!m_analyzer.findPeaksPos(raw.data(), raw.size()))
      return;
    if (!m_analyzer.calcPeaksResult(algo, removeBL))
      return;

    // 2) 取回“用于显示的信号”：未去本底 or 已去本底
    uint16_t *signal = nullptr;
    std::size_t signalSize = 0;
    m_analyzer.signalData(signal, signalSize);
    if (!signal || signalSize == 0)
      return;

    std::vector<uint16_t> disp(signal, signal + signalSize);

    // 3) 原始数据表填充
    {
      QSignalBlocker blk(m_dataModel);
      if (m_dataModel->columnCount() < static_cast<int>(disp.size()))
        m_dataModel->setColumnCount(static_cast<int>(disp.size()));

      QList<QStandardItem *> items;
      items.reserve(static_cast<int>(disp.size()));
      for (uint16_t v : disp) {
        auto *it = new QStandardItem();
        it->setData(v, Qt::EditRole);
        items.append(it);
      }
      m_dataModel->appendRow(items);
    }

    // 4) 峰位 + 曲线
    std::vector<quint16> peakPosVect;
    peakPosVect.reserve(m_peakVect.size());
    for (int i = 0; i < m_peakVect.size(); ++i) {
      peakPosVect.push_back(static_cast<quint16>(
          m_analyzer.peakIndexBy(static_cast<PeakType>(i))));
    }
    ui->chartWgt->appendRawData(disp, peakPosVect, removeBL);
  };

  if (!m_allRawSignals.isEmpty()) {
    for (const auto &raw : m_allRawSignals)
      addOneRow(raw);
  } else {
    for (const auto &pr : m_rawDataVect)
      addOneRow(pr.first);
  }

  applyPeakRangesToRawView();
}
