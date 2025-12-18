#include "MeasPageWgt.h"

#include <QFileDialog>
#include <QHeaderView>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QScrollBar>
#include <QStandardItem>
#include <QValueAxis>
#include <array>
#include <cmath>

#include "Database/Po/SampTypePo.h"
#include "Database/Show/PoEnumMappings.h"
#include "Database/calibfit/Fluor/SignalAnalyzer.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "Public/NetWork/TcpSocket.h"
#include "ui_MeasPageWgt.h"

#include "signal.pb.h"

namespace {

constexpr int kMaxUiPeaks = 4;             // UI 最多显示 4 个峰
constexpr std::size_t kMaxRawBytes = 2560; // 与协议对齐的最大原始字节数

QString mappedFormulaExpr(FormulaType type, PeakType p1, PeakType p2,
                          PeakType p3) {
  QString s = EnumMappings::toText(type); // "P1/(P2+P3)" 这种
  s.replace(QStringLiteral("P1"), EnumMappings::toText(p1));
  s.replace(QStringLiteral("P2"), EnumMappings::toText(p2));
  s.replace(QStringLiteral("P3"), EnumMappings::toText(p3));
  s.replace(" ", "");
  return s;
}

// 根据 SubItem 的公式配置生成一个可显示的标签
QString subItemFormulaLabel(const SubItemPtr &subItem) {
  if (subItem.isNull())
    return QStringLiteral("--");
  return mappedFormulaExpr(subItem->m_formulaType, subItem->m_p1, subItem->m_p2,
                           subItem->m_p3);
}

inline QMap<QString, QVector<RawDataPtr>> &rawDataCache() {
  return DataSrv::instance().rawDataMap();
}

inline const QMap<QString, QVector<RawDataPtr>> &rawDataCacheConst() {
  return DataSrv::instance().rawDataMap();
}

QString makeIndexKey(int subIndex, int sampIndex) {
  return QStringLiteral("%1-%2").arg(subIndex).arg(sampIndex);
}

int findSubItemIndex(const ItemPtr &item, const SubItemPtr &subItem) {
  if (item.isNull() || subItem.isNull())
    return -1;

  const auto &subs = item->m_subItemPtrVect;
  for (int idx = 0; idx < subs.size(); ++idx) {
    const auto &ptr = subs.at(idx);
    if (ptr.isNull())
      continue;
    if (ptr == subItem || ptr->m_id == subItem->m_id)
      return idx;
  }
  return -1;
}

int findSampTypeIndex(const ItemPtr &item, const SampTypePtr &sampType) {
  if (item.isNull() || sampType.isNull())
    return -1;

  const auto &sampTypes = item->m_sampTypePtrVect;
  for (int idx = 0; idx < sampTypes.size(); ++idx) {
    const auto &ptr = sampTypes.at(idx);
    if (ptr.isNull())
      continue;
    if (ptr == sampType || ptr->m_id == sampType->m_id)
      return idx;
  }
  return -1;
}

// 用 Item 的峰配置刷新 SignalAnalyzer 的峰窗口
void setAnalyzerPeakInfoFromItem(SignalAnalyzer &analyzer,
                                 const ItemPtr &item) {
  if (item.isNull()) {
    analyzer.setPeakInfo(nullptr, 0);
    return;
  }

  std::array<PeakInfo, kMaxPeaks> infos{};
  std::size_t sz = 0;
  const auto &peaks = item->m_peakPtrVect;
  for (int i = 0; i < peaks.size() && sz < infos.size(); ++i) {
    const auto &p = peaks.at(i);
    if (p.isNull())
      continue;
    infos[sz] = PeakInfo{p->m_peakType, static_cast<uint32_t>(p->m_startPos),
                         static_cast<uint32_t>(p->m_endPos),
                         static_cast<uint32_t>(p->m_number)};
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
}

MeasPageWgt::~MeasPageWgt() { delete ui; }

void MeasPageWgt::applyTheme(ThemeMode theme) {
  IPageWidget::applyTheme(theme);
  if (ui && ui->chartWgt)
    ui->chartWgt->applyTheme(theme);
}

void MeasPageWgt::onEnter(EPageModel) {
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &MeasPageWgt::frameReady);

  // 1.初始化界面选择
  ItemPtr ptr = DataSrv::instance().itemPtr();
  rawDataCache().clear();
  populateSubItemList(ptr, 0);
  populateSampTypeList(ptr, 0);

  // 2.初始化数据
  qx_query query;
  query.where("item_id").isEqualTo((int)ptr->m_id);
  QVector<RawDataPtr> rawDataVect;
  qx::dao::fetch_by_query(query, rawDataVect);
  auto &rawDataMap = rawDataCache();
  for (const auto &rdPtr : rawDataVect) {
    if (rdPtr.isNull() || rdPtr->m_subItemPtr.isNull() ||
        rdPtr->m_sampTypePtr.isNull())
      continue;
    const int subIndex = findSubItemIndex(ptr, rdPtr->m_subItemPtr);
    const int sampIndex = findSampTypeIndex(ptr, rdPtr->m_sampTypePtr);
    if (subIndex < 0 || sampIndex < 0)
      continue;
    const QString idx = rawDataIndex(subIndex, sampIndex);
    if (rawDataMap.contains(idx)) {
      rawDataMap[idx].append(rdPtr);
    } else {
      rawDataMap[idx] = {rdPtr};
    }
  }

  ui->chartWgt->setPeakVect(ptr->m_peakPtrVect);
  ui->chartWgt->setPeakAlgor(static_cast<int>(ptr->m_peakAlgor));
  // m_signalAnalyzer.setPeakWindows(buildPeakWindows(ptr->m_peakPtrVect));
  this->onSwitchRawData();
}

bool MeasPageWgt::onLeave(EPageModel next) {
  Q_UNUSED(next)

  auto cleanUp = [this]() {
    disconnect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
               &MeasPageWgt::frameReady);
    rawDataCache().clear();
    m_delRawDataVect.clear();
  };

  if (!isChangeData()) {
    cleanUp();
    return true;
  }

  QMessageBox msgBox(this);
  msgBox.setIcon(QMessageBox::Question);
  msgBox.setWindowTitle(tr("提示"));
  msgBox.setText(tr("是否保存更改？"));

  // QPushButton *btnEdit =
  msgBox.addButton(tr("继续实验"), QMessageBox::DestructiveRole);
  QPushButton *btnExit =
      msgBox.addButton(tr("放弃更改"), QMessageBox::RejectRole);
  QPushButton *btnSave =
      msgBox.addButton(tr("保存更改"), QMessageBox::AcceptRole);

  msgBox.setDefaultButton(btnSave);
  msgBox.exec();

  if (msgBox.clickedButton() == btnSave) {
    save();
    cleanUp();
    return true;
  }

  if (msgBox.clickedButton() == btnExit) {
    giveUp();
    cleanUp();
    return true;
  }

  // 继续编辑
  return false;
}

void MeasPageWgt::save() {
  QVector<RawDataPtr> delRawDataVect;
  for (auto rdPtr : m_delRawDataVect) {
    if (rdPtr->m_id != -1)
      delRawDataVect.append(rdPtr);
  }

  QVector<RawDataPtr> saveRawDataVect;
  for (auto rdPtrVect : rawDataCacheConst().values()) {
    saveRawDataVect.append(rdPtrVect);
  }

  qx::QxSession session;
  if (!delRawDataVect.isEmpty())
    session += qx::dao::destroy_by_id(delRawDataVect);
  session += qx::dao::save(saveRawDataVect);

  m_delRawDataVect.clear();
  IPageWidget::save();
}

void MeasPageWgt::giveUp() {
  m_delRawDataVect.clear();
  IPageWidget::giveUp();
}

void MeasPageWgt::onSwitchRawData() {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow == -1 || sampTypeRow == -1) {
    QMessageBox::critical(this, tr("错误"), tr("数据库错误！"));
    this->setEnabled(false);
    return;
  }
  this->setEnabled(true);

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
  // int solubIdx = ui->cbbSolNo->currentIndex() ;

  // 根据 SubItemPo 的 m_p1/m_p2/m_p3 + m_formulaType 自适应公式名字
  if (!subItem.isNull()) {
    const QString expr = mappedFormulaExpr(
        subItem->m_formulaType, subItem->m_p1, subItem->m_p2, subItem->m_p3);
    if (subItem->m_formulaType == FormulaType::P1OverP1PlusP2PlusP3) {
      updateResultHeaderLabel(expr, true);
    } else {
      m_resultModel->setHeaderData(0, Qt::Horizontal, expr);
    }

  } else {
    m_resultModel->setHeaderData(0, Qt::Horizontal, QStringLiteral("--"));
  }

  // 移除老的数据
  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  // m_statisModel->removeRows(0, m_statisModel->rowCount());
  ui->chartWgt->removeAllRawData();

  // 设置新的数据
  const QString key = rawDataIndex(subItemRow, sampTypeRow);
  const auto rawDataVect = rawDataCacheConst().value(key);
  for (int i = 0; i < rawDataVect.size(); i++) {
    auto rdPtr = rawDataVect[i];
    if (rdPtr->m_solubIdx == ui->cbbSolNo->currentIndex() ||
        ui->cbxSlobShowAll->isChecked())
      this->appendRawData(rdPtr->m_rawData, i);
  }
}
void MeasPageWgt::onSelectModel(const QItemSelection &selected,
                                const QItemSelection &deselected) {
  auto *selectionModel = qobject_cast<QItemSelectionModel *>(sender());

  if (selectionModel == ui->tableViewData->selectionModel()) {
    selectionModel = ui->tableViewResult->selectionModel();
  } else {
    selectionModel = ui->tableViewData->selectionModel();
  }

  disconnect(selectionModel, &QItemSelectionModel::selectionChanged, this,
             &MeasPageWgt::onSelectModel);
  for (QModelIndex index : selected.indexes()) {
    QItemSelection itemSelection;
    selectionModel->select(index, QItemSelectionModel::Select |
                                      QItemSelectionModel::Rows);
  }
  for (QModelIndex index : deselected.indexes()) {
    QItemSelection itemSelection;
    selectionModel->select(index, QItemSelectionModel::Deselect |
                                      QItemSelectionModel::Rows);
  }
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &MeasPageWgt::onSelectModel);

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

void MeasPageWgt::frameReady(TcpSocket::EventType event,
                             Instruction instruction, QByteArray data) {
  if (event == TcpSocket::DE_Timeout) {
    LOG_INFO << "timeout";
    emit changeEnable(true);
    return;
  }

  if (event != TcpSocket::DE_Received)
    return;

  if (instruction != Instruction::ContinuousMeasure)
    return;

  ItemPtr itemPtr = DataSrv::instance().itemPtr();
  if (itemPtr.isNull())
    return;

  const int subItemRow = ui->listSubItem->currentRow();
  const int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow < 0 || subItemRow >= itemPtr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= itemPtr->m_sampTypePtrVect.size())
    return;

  SubItemPtr subItem = itemPtr->m_subItemPtrVect.at(subItemRow);
  SampTypePtr sampType = itemPtr->m_sampTypePtrVect.at(sampTypeRow);
  if (subItem.isNull() || sampType.isNull())
    return;

  const int solubIdx = ui->cbbSolNo->currentIndex();

  fluor::signalRpy rpy;
  if (!rpy.ParseFromArray(data.constData(), data.size())) {
    QMessageBox::warning(this, tr("警告"), tr("仪器回复错误！"));
    return;
  }

  // 1) 从 data_le() 串里解析出 16bit 原始信号（兼容 DebugPage 的写法）
  const std::string raw = rpy.data_le();
  const size_t rawSize = raw.size();
  const size_t offset = (rawSize >= 2) ? 2 : 0; // 协议前导2字节长度/保留
  if (rawSize <= offset) {
    QMessageBox::warning(this, tr("警告"), tr("数据长度异常"));
    return;
  }
  const size_t nbytes = std::min(rawSize - offset, kMaxRawBytes);
  const size_t sampleCount = nbytes / 2;
  if (sampleCount == 0) {
    QMessageBox::warning(this, tr("警告"), tr("采样点数为0"));
    return;
  }

  // 2) 把设备格式转成旧 ContiMeasRpy.m_data 的格式：
  //    [4字节保留全0] + hi,lo,hi,lo,... 方便 decodeRawSignal 复用
  QByteArray encoded;
  encoded.resize(int((sampleCount + 2) * 2));
  encoded[0] = encoded[1] = encoded[2] = encoded[3] = 0;
  for (size_t i = 0; i < sampleCount; ++i) {
    const uint8_t hi = static_cast<uint8_t>(raw[offset + i * 2]);
    const uint8_t lo = static_cast<uint8_t>(raw[offset + i * 2 + 1]);
    const int byteIdx = int((i + 2) * 2);
    encoded[byteIdx] = static_cast<char>(hi);
    encoded[byteIdx + 1] = static_cast<char>(lo);
  }

  // 3) 放入 RawData 缓存
  const QString key = rawDataIndex(subItemRow, sampTypeRow);
  auto &rawDataVect = rawDataCache()[key];

  RawDataPtr rdPtr(new RawDataPo);
  rdPtr->m_id = -1;
  rdPtr->m_rawData = encoded;
  rdPtr->m_itemPtr = itemPtr;
  rdPtr->m_solubIdx = solubIdx;
  rdPtr->m_subItemPtr = subItem;
  rdPtr->m_sampTypePtr = sampType;
  rawDataVect.append(rdPtr);

  emit valueChange();

  // 4) 如果当前溶液需要显示，则追加到表格 + 曲线
  if (rdPtr->m_solubIdx == ui->cbbSolNo->currentIndex() ||
      ui->cbxSlobShowAll->isChecked()) {
    this->appendRawData(rdPtr->m_rawData, rawDataVect.size() - 1);
  }

  // 5) 计数 & 解锁按钮
  m_runTimes++;
  if (m_runTimes == ui->sbxCount->value())
    emit changeEnable(true);
}

void MeasPageWgt::initUi() {
  connect(ui->listSubItem, &QListWidget::currentRowChanged, this,
          &MeasPageWgt::onSwitchRawData);
  connect(ui->listSampType, &QListWidget::currentRowChanged, this,
          &MeasPageWgt::onSwitchRawData);
  connect(ui->cbbSolNo, qOverload<int>(&QComboBox::currentIndexChanged), this,
          &MeasPageWgt::onSwitchRawData);
  connect(ui->cbxSlobShowAll, &QCheckBox::clicked, this,
          &MeasPageWgt::onSwitchRawData);
}

void MeasPageWgt::initModel() {
  m_dataModel = new QStandardItemModel(0, 600, this);
  m_resultModel = new QStandardItemModel(0, 5, this);
  m_statisModel = new QStandardItemModel(5, 3, this);

  m_resultModel->setHorizontalHeaderLabels({"--", "X1", "X2", "X3", "X4"});
  m_statisModel->setVerticalHeaderLabels({"--", "X1", "X2", "X3", "X4"});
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

void MeasPageWgt::appendRawData(QByteArray rawData, int row) {
  ItemPtr itemPtr = DataSrv::instance().itemPtr();
  if (itemPtr.isNull())
    return;

  const int subItemRow = ui->listSubItem->currentRow();
  const int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow < 0 || subItemRow >= itemPtr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= itemPtr->m_sampTypePtrVect.size())
    return;

  SubItemPtr subItem = itemPtr->m_subItemPtrVect.at(subItemRow);
  SampTypePtr sampType = itemPtr->m_sampTypePtrVect.at(sampTypeRow);
  if (subItem.isNull() || sampType.isNull())
    return;

  // 1) 设置峰信息（从 Item 的峰配置）
  setAnalyzerPeakInfoFromItem(m_signalAnalyzer, itemPtr);

  // 2) 从 RawDataPo::m_rawData 取出真正的 16bit 流：
  //    当前格式为：[4字节保留] + hi,lo,hi,lo,...
  const int totalBytes = rawData.size();
  if (totalBytes <= 4)
    return;

  const auto *bytes =
      reinterpret_cast<const uint8_t *>(rawData.constData() + 4);
  const std::size_t byteCount = static_cast<std::size_t>(totalBytes - 4);

  // 3) 找峰位置 + 计算峰结果（使用 Item 的算法 & 去本底选项）
  if (!m_signalAnalyzer.findPeaksPos(bytes, byteCount))
    return;

  const PeakAlgor algor = itemPtr->m_peakAlgor;
  const bool removeBL = itemPtr->m_isRemoveBase;
  if (!m_signalAnalyzer.calcPeaksResult(algor, removeBL))
    return;

  // 4) 计算“最终结果 + X1~X4”
  std::array<double, 5> results{};
  results[0] = m_signalAnalyzer.calcFinalResult(
      subItem->m_p1, subItem->m_p2, subItem->m_p3, subItem->m_formulaType);
  results[1] = m_signalAnalyzer.peakResultBy(PeakType::PT_X1);
  results[2] = m_signalAnalyzer.peakResultBy(PeakType::PT_X2);
  results[3] = m_signalAnalyzer.peakResultBy(PeakType::PT_X3);
  results[4] = m_signalAnalyzer.peakResultBy(PeakType::PT_X4);

  // 5) 根据 SubItem 的公式更新表头
  const QString formulaLabel = subItemFormulaLabel(subItem);
  updateResultHeaderLabel(formulaLabel);

  // 6) 取回“用于显示的信号”（是否去本底由 itemPtr->m_isRemoveBase 控制）
  uint16_t *signalPtr = nullptr;
  std::size_t signalSize = 0;
  m_signalAnalyzer.signalData(signalPtr, signalSize);
  if (!signalPtr || signalSize == 0)
    return;

  std::vector<uint16_t> signalVect(signalPtr, signalPtr + signalSize);

  // ---- 原始数据表 ----
  QList<QStandardItem *> dataItems;
  dataItems.reserve(int(signalVect.size()));
  for (uint16_t v : signalVect) {
    auto *it = new QStandardItem();
    it->setData(int(v), Qt::EditRole);
    it->setData(row, Qt::UserRole); // 记住在 rawDataVect 里的索引
    dataItems.append(it);
  }
  if (m_dataModel->columnCount() < dataItems.size())
    m_dataModel->setColumnCount(dataItems.size());
  m_dataModel->appendRow(dataItems);

  // ---- 结果表：第0列=最终结果，其后 X1..X4 ----
  QList<QStandardItem *> resultItems;
  resultItems.reserve(5);
  for (int c = 0; c < 5; ++c) {
    auto *it = new QStandardItem();
    it->setData(results[std::size_t(c)], Qt::EditRole);
    it->setData(row, Qt::UserRole); // 同步删除时用
    resultItems.append(it);
  }
  m_resultModel->appendRow(resultItems);

  // ---- 曲线 + 峰位置（按照 Item 的峰配置顺序）----
  std::vector<quint16> peakPosVect;
  peakPosVect.reserve(
      std::min<int>(itemPtr->m_peakPtrVect.size(), kMaxUiPeaks));
  for (const auto &p : itemPtr->m_peakPtrVect) {
    if (p.isNull())
      continue;
    const auto t = p->m_peakType;
    peakPosVect.push_back(
        static_cast<quint16>(m_signalAnalyzer.peakIndexBy(t)));
    if (peakPosVect.size() >= kMaxUiPeaks)
      break;
  }
  ui->chartWgt->appendRawData(signalVect, peakPosVect, removeBL);
}

QString MeasPageWgt::rawDataIndex(int subIndex, int sampIndex) {
  if (subIndex == -1)
    subIndex = ui->listSubItem->currentRow();
  if (sampIndex == -1)
    sampIndex = ui->listSampType->currentRow();

  if (subIndex < 0)
    subIndex = 0;
  if (sampIndex < 0)
    sampIndex = 0;

  return makeIndexKey(subIndex, sampIndex);
}

void MeasPageWgt::updateResultHeaderLabel(const QString &label,
                                          bool adjustColumnWidth) {
  const QString headerLabel =
      label.isEmpty() ? QStringLiteral("--") : label.trimmed();

  m_resultModel->setHeaderData(0, Qt::Horizontal, headerLabel);
  m_statisModel->setHeaderData(0, Qt::Vertical, headerLabel);

  if (adjustColumnWidth && ui && ui->tableViewResult)
    ui->tableViewResult->resizeColumnToContents(0);
}

void MeasPageWgt::populateSubItemList(const ItemPtr &ptr, int defaultRow) {
  ui->listSubItem->blockSignals(true);
  ui->listSubItem->clear();
  for (const auto &siPtr : ptr->m_subItemPtrVect) {
    const QString name = siPtr.isNull() ? QString() : siPtr->m_name;
    ui->listSubItem->addItem(name);
  }
  if (defaultRow < 0 || defaultRow >= ui->listSubItem->count())
    defaultRow = ui->listSubItem->count() > 0 ? 0 : -1;
  ui->listSubItem->setCurrentRow(defaultRow);
  ui->listSubItem->blockSignals(false);
}

void MeasPageWgt::populateSampTypeList(const ItemPtr &ptr, int defaultRow) {
  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  const auto &sampTypes = ptr->m_sampTypePtrVect;
  for (const auto &stPtr : sampTypes) {
    const QString label =
        stPtr.isNull() ? QString() : EnumMappings::toText(stPtr->m_sampType);
    ui->listSampType->addItem(label);
  }
  if (defaultRow < 0 || defaultRow >= ui->listSampType->count())
    defaultRow = ui->listSampType->count() > 0 ? 0 : -1;
  ui->listSampType->setCurrentRow(defaultRow);
  ui->listSampType->blockSignals(false);
}

void MeasPageWgt::on_btnMeasure_clicked() {
  if (!TcpSocket::instance().isConnection()) {
    QMessageBox::warning(this, tr("警告"),
                         tr("未连接到仪器！请点击右下角红色方块去连接设备"));
    return;
  }

  m_runTimes = 0;
  emit changeEnable(false);

  const auto igPtr = DataSrv::instance().itemPtr();
  if (igPtr.isNull()) {
    QMessageBox::warning(this, tr("警告"), tr("项目信息为空"));
    emit changeEnable(true);
    return;
  }

  fluor::signalRqs rqs;
  rqs.set_point(static_cast<uint32_t>(igPtr->m_collectingPoints));
  rqs.set_count(static_cast<uint32_t>(ui->sbxCount->value()));
  rqs.set_interval(static_cast<uint32_t>(ui->sbxInterval->value()));

  std::string out;
  out.resize(rqs.ByteSizeLong());
  if (!rqs.SerializeToArray(out.data(), static_cast<int>(out.size()))) {
    QMessageBox::warning(this, tr("警告"), tr("帧错误"));
    emit changeEnable(true);
    return;
  }

  TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure,
                                  QByteArray::fromStdString(out));
}

void MeasPageWgt::on_btnClearAll_clicked() {
  auto rst = QMessageBox::question(this, tr(""),
                                   tr("你真的要删除当前表格的全部数据吗?"));
  if (rst == QMessageBox::No)
    return;

  // 移除模型
  auto key = rawDataIndex();
  if (ui->cbxSlobShowAll->isChecked()) {
    m_delRawDataVect.append(rawDataCache().take(key));
  } else {
    auto &rdVect = rawDataCache()[key];
    for (int i = rdVect.size() - 1; i >= 0; i--) {
      if (rdVect[i]->m_solubIdx == ui->cbbSolNo->currentIndex()) {
        m_delRawDataVect.append(rdVect.takeAt(i));
      }
    }
  }

  // 移除表格图表视图
  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  // m_statisModel->removeRows(0, m_statisModel->rowCount());
  ui->chartWgt->removeAllRawData();

  emit valueChange();
}

void MeasPageWgt::on_btnDelRows_clicked() {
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

    // 处理数据模型
    auto key = rawDataIndex();
    auto vectIdx =
        m_dataModel->data(m_dataModel->index(row, 0), Qt::UserRole).toInt();
    auto &cache = rawDataCache();
    m_delRawDataVect.append(cache[key].takeAt(vectIdx));
    // if (ui->cbxSlobShowAll->isChecked()) {
    //   m_delRawDataVect.append(m_rawDataMap[key].takeAt(row));
    // }

    // 移除表格、图表视图
    m_dataModel->removeRow(row);
    m_resultModel->removeRow(row);
    ui->chartWgt->removeOneRawData(row);
  }

  emit valueChange();
}

void MeasPageWgt::on_btnClearAllData_clicked() {
  auto rst = QMessageBox::question(this, tr(""),
                                   tr("你真的要删除项目的所有实验数据吗?"));
  if (rst == QMessageBox::No)
    return;

  // 移除模型
  QVector<RawDataPtr> saveRawDataVect;
  for (auto key : rawDataCache().keys()) {
    m_delRawDataVect.append(rawDataCache().take(key));
  }

  saveRawDataVect.clear();

  // auto key = rawDataIndex();
  // if (ui->cbxSlobShowAll->isChecked()) {
  //   m_delRawDataVect.append(m_rawDataMap.take(key));
  // } else {
  //   auto &rdVect = m_rawDataMap[key];
  //   for (int i = rdVect.size() - 1; i >= 0; i--) {
  //     if (rdVect[i]->m_solubIdx == ui->cbbSolNo->currentIndex()) {
  //       m_delRawDataVect.append(rdVect.takeAt(i));
  //     }
  //   }
  // }

  // 移除表格图表视图
  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  // m_statisModel->removeRows(0, m_statisModel->rowCount());
  ui->chartWgt->removeAllRawData();

  emit valueChange();
}

void MeasPageWgt::on_btnCalcResult_clicked() {
  const int cols = 5; // X1‥X4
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

void MeasPageWgt::on_commandLinkButton_clicked() {
  if (isChangeData()) {
    QMessageBox::warning(this, tr("提示"), tr("请先保存数据后再去拟合！"));
    return;
  }

  auto rst = QMessageBox::question(
      this, tr("提示"), tr("是否执行操作，执行后会覆盖原有的拟合数据"));
  if (rst != QMessageBox::Yes)
    return;

  const QString key = rawDataIndex();
  const auto vect = rawDataCacheConst().value(key);
  if (vect.isEmpty())
    return;

  ItemPtr ptr = DataSrv::instance().itemPtr();
  if (ptr.isNull())
    return;

  const int subItemRow = ui->listSubItem->currentRow();
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size())
    return;

  SubItemPtr subItem = ptr->m_subItemPtrVect[subItemRow];
  if (subItem.isNull())
    return;

  // 按溶液号累加：<solubIdx, <count, sum>>
  QMap<int, std::pair<int, double>> stat;

  for (const auto &rPtr : vect) {
    if (rPtr.isNull())
      continue;

    const QByteArray &rawData = rPtr->m_rawData;
    if (rawData.size() <= 4)
      continue;

    // 设置峰窗口
    setAnalyzerPeakInfoFromItem(m_signalAnalyzer, ptr);

    const auto *bytes =
        reinterpret_cast<const uint8_t *>(rawData.constData() + 4);
    const std::size_t byteCount = static_cast<std::size_t>(rawData.size() - 4);

    if (!m_signalAnalyzer.findPeaksPos(bytes, byteCount))
      continue;

    const PeakAlgor algor = ptr->m_peakAlgor;
    const bool removeBL = ptr->m_isRemoveBase;
    if (!m_signalAnalyzer.calcPeaksResult(algor, removeBL))
      continue;

    const double val = m_signalAnalyzer.calcFinalResult(
        subItem->m_p1, subItem->m_p2, subItem->m_p3, subItem->m_formulaType);

    auto &bucket = stat[rPtr->m_solubIdx];
    bucket.first += 1;
    bucket.second += val;
  }

  if (stat.isEmpty())
    return;

  QVariantList avgList;
  for (auto it = stat.cbegin(); it != stat.cend(); ++it) {
    const int cnt = it.value().first;
    const double sum = it.value().second;
    const double avg = (cnt > 0) ? (sum / cnt) : 0.0;
    avgList << avg; // key（溶液序号）按升序遍历
  }

  avgList << ui->listSubItem->currentRow() << ui->listSampType->currentRow();

  emit switchPage(EFitting, avgList);
}

void MeasPageWgt::on_btnExport_clicked() {
  // 选择导出文件
  const QString fileName = QFileDialog::getSaveFileName(
      this, QDir::homePath() + "/fluor_measure_table.csv",
      tr("fluor_measure_table.csv"), "*.csv");
  if (fileName.isEmpty())
    return;

  ItemPtr ptr = DataSrv::instance().itemPtr();
  if (ptr.isNull()) {
    QMessageBox::warning(this, tr("错误"), tr("项目数据为空，无法导出！"));
    return;
  }

  const auto &cache = rawDataCacheConst();
  if (cache.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("当前没有数据可以导出！"));
    return;
  }

  // 统一配置峰窗口
  SignalAnalyzer analyzer;
  std::array<PeakInfo, kMaxPeaks> peakInfos{};
  std::size_t peakCount = 0;
  const auto &peakVect = ptr->m_peakPtrVect;
  for (int i = 0; i < peakVect.size() && peakCount < peakInfos.size(); ++i) {
    const auto &p = peakVect.at(i);
    if (p.isNull())
      continue;
    PeakInfo info;
    info.type = p->m_peakType;
    info.startPos = static_cast<uint32_t>(p->m_startPos);
    info.endPos = static_cast<uint32_t>(p->m_endPos);
    info.number = static_cast<uint32_t>(p->m_number);
    peakInfos[peakCount++] = info;
  }
  analyzer.setPeakInfo(peakCount ? peakInfos.data() : nullptr, peakCount);

  QString tableStr;
  // 结果标签：第 0 个位置后面会根据子项公式动态替换
  QStringList resultLabelList{"--", "X1", "X2", "X3", "X4"};
  const QString serialLabel = tr("序列号");

  // 遍历所有 [子项目-样本类型]
  for (int siIdx = 0; siIdx < ptr->m_subItemPtrVect.size(); ++siIdx) {
    const auto &siPtr = ptr->m_subItemPtrVect[siIdx];
    if (siPtr.isNull())
      continue;

    // 当前子项对应的公式名称（例如 X1/(X2+X3)）
    resultLabelList[0] = mappedFormulaExpr(siPtr->m_formulaType, siPtr->m_p1,
                                           siPtr->m_p2, siPtr->m_p3);

    const auto &sampTypes = ptr->m_sampTypePtrVect;
    for (int stIdx = 0; stIdx < sampTypes.size(); ++stIdx) {
      const auto &stPtr = sampTypes[stIdx];
      if (stPtr.isNull())
        continue;

      const QString key = rawDataIndex(siIdx, stIdx);
      if (!cache.contains(key))
        continue;

      const auto rawVectAll = cache.value(key);
      if (rawVectAll.isEmpty())
        continue;

      // 按溶度（溶液序号）分组：m_solubIdx -> 多个 RawData
      QMap<int, QVector<RawDataPtr>> groupedBySolub;
      for (const auto &rdPtr : rawVectAll) {
        if (rdPtr.isNull())
          continue;
        groupedBySolub[rdPtr->m_solubIdx].append(rdPtr);
      }

      // 遍历该 [子项目-样本类型] 下的每一个溶度
      for (auto it = groupedBySolub.cbegin(); it != groupedBySolub.cend();
           ++it) {
        const int solubIdx = it.key(); // 溶度序号，从 0 开始
        const auto &rawVect = it.value();
        if (rawVect.isEmpty())
          continue;

        // === 标题：子项目-样本类型 (溶液N) + "原始数据" ===
        tableStr += QString("%1-%2 (%3)\n%4\n%5\n")
                        .arg(siPtr->m_name)
                        .arg(EnumMappings::toText(stPtr->m_sampType))
                        .arg(tr("溶液%1").arg(solubIdx + 1))
                        .arg(tr("原始数据"))
                        .arg(serialLabel);

        // 当前溶度下每次测量的计算结果：一行= [最终结果, X1, X2, X3, X4]
        QVector<std::array<double, 5>> resultRows;
        QVector<int> resultSerials;
        resultSerials.reserve(rawVect.size());

        // === 原始数据 + 计算结果 ===
        for (const auto &rdPtr : rawVect) {
          if (rdPtr.isNull())
            continue;

          const QByteArray &rawData = rdPtr->m_rawData;
          if (rawData.size() <= 4)
            continue;

          // 跳过前 4 字节保留区，从后面的 hi,lo,hi,lo,... 开始
          const auto *bytes =
              reinterpret_cast<const uint8_t *>(rawData.constData() + 4);
          const std::size_t byteCount =
              static_cast<std::size_t>(rawData.size() - 4);

          // 找峰 + 计算峰结果（是否去本底由 Item 控制）
          if (!analyzer.findPeaksPos(bytes, byteCount))
            continue;
          if (!analyzer.calcPeaksResult(ptr->m_peakAlgor, ptr->m_isRemoveBase))
            continue;

          const int serialNumber =
              (rdPtr->m_id > 0) ? static_cast<int>(rdPtr->m_id)
                                : (resultRows.size() + 1);

          // 1) 导出当前这次的“原始信号”（已经按 removeBase 处理）
          uint16_t *sig = nullptr;
          std::size_t sigSize = 0;
          analyzer.signalData(sig, sigSize);
          if (sig && sigSize > 0) {
            QStringList parts;
            parts.reserve(static_cast<int>(sigSize) + 1);
            parts << QString::number(serialNumber);
            for (std::size_t i = 0; i < sigSize; ++i)
              parts << QString::number(sig[i]);
            tableStr += parts.join(",");
            tableStr += "\n";
          }

          // 2) 计算本次的结果向量：[公式结果, X1, X2, X3, X4]
          std::array<double, 5> oneRow{};
          oneRow[0] = analyzer.calcFinalResult(
              siPtr->m_p1, siPtr->m_p2, siPtr->m_p3, siPtr->m_formulaType);
          oneRow[1] = analyzer.peakResultBy(PeakType::PT_X1);
          oneRow[2] = analyzer.peakResultBy(PeakType::PT_X2);
          oneRow[3] = analyzer.peakResultBy(PeakType::PT_X3);
          oneRow[4] = analyzer.peakResultBy(PeakType::PT_X4);
          resultRows.append(oneRow);
          resultSerials.append(serialNumber);
        }

        // === 计算结果表 ===
        tableStr += tr("计算结果\n");
        tableStr += serialLabel;
        tableStr += ",";
        tableStr += resultLabelList.join(",");
        tableStr += "\n";

        for (int r = 0; r < resultRows.size(); ++r) {
          const auto &row = resultRows.at(r);
          QStringList rowParts;
          rowParts.reserve(1 + 5);
          rowParts << QString::number(resultSerials.value(r, r + 1));
          for (int c = 0; c < 5; ++c) {
            rowParts << QString::number(row[c], 'f', 5);
          }
          tableStr += rowParts.join(",");
          tableStr += "\n";
        }

        // === 统计结果（对当前“溶度”的所有重复测量做统计） ===
        const int nRows = resultRows.size();
        if (nRows > 0) {
          tableStr += tr("统计结果\n");
          tableStr += tr("项目,平均值,标准差,变异系数\n");

          for (int col = 0; col < 5; ++col) {
            double sum = 0.0;
            double sumSq = 0.0;
            int cnt = 0;
            for (int r = 0; r < nRows; ++r) {
              const double v = resultRows[r][col];
              sum += v;
              sumSq += v * v;
              ++cnt;
            }

            double mean = 0.0;
            double sd = 0.0;
            double cv = 0.0;
            if (cnt > 0) {
              mean = sum / cnt;
              double var = 0.0;
              if (cnt > 1)
                var = (sumSq - sum * sum / cnt) / (cnt - 1); // 无偏估计
              if (var > 0.0)
                sd = std::sqrt(var);
              if (mean != 0.0)
                cv = sd / mean;
            }

            tableStr += resultLabelList[col];
            tableStr += ",";
            tableStr += QString::number(mean, 'f', 5);
            tableStr += ",";
            tableStr += QString::number(sd, 'f', 5);
            tableStr += ",";
            tableStr += QString::number(cv, 'f', 5);
            tableStr += "\n";
          }
        }

        // 小节之间空一行，方便阅读
        tableStr += "\n";
      }
    }
  }

  QFile file(fileName);
  if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    file.write(tableStr.toUtf8());
    file.close();
  }
}
