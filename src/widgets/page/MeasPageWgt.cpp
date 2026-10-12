#include "MeasPageWgt.h"

#include <QFileDialog>
#include <QHeaderView>
#include <QMessageBox>
#include <QScrollBar>
#include <QStandardItem>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#include "database/po/SampTypePo.h"
#include "database/show/PoEnumMappings.h"
#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "middle/delegate/DoubleSpinBoxDelegate.h"
#include "middle/service/DataSrv.h"
#include "public/network/DeviceServer.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "ui_MeasPageWgt.h"

namespace {

constexpr int kMaxUiPeaks = 4;         // UI 最多显示 4 个峰
constexpr int kMaxDisplaySubItems = 3; // 测量页最多显示 3 个子项目结果
constexpr int kPeakResultOffset = kMaxDisplaySubItems;
constexpr int kResultColumnCount = kMaxDisplaySubItems + kMaxUiPeaks;
constexpr std::size_t kMaxRawBytes = 2560; // 与协议对齐的最大原始字节数
constexpr int kAllSolubRow = 0;        // 溶液列表第 0 行表示“全部溶液”

// 用 Item 的峰配置刷新 SignalAnalyzer 的峰窗口
void setAnalyzerPeakInfoFromItem(SignalAnalyzer &analyzer,
                                 const ItemPtr &item) {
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
  connect(&DeviceServer::instance(), &DeviceServer::signalAcqReceivedFromDevice,
          this, &MeasPageWgt::onSignalAcqReceived);
  ItemPtr ptr = DataSrv::instance().itemPtr();
  if (ptr.isNull()) {
    this->setEnabled(false);
    return;
  }

  auto &rawDataMap = DataSrv::instance().rawDataMap();
  rawDataMap.clear();

  QStringList resultLabels;
  resultLabels.reserve(kResultColumnCount);
  const int subCount =
      std::min(kMaxDisplaySubItems, ptr->m_subItemPtrVect.size());
  for (int i = 0; i < kMaxDisplaySubItems; ++i) {
    if (i < subCount) {
      const auto &sub = ptr->m_subItemPtrVect.at(i);
      QString rstStr =
          EnumMappings::toText(sub->m_formulaType); // "P1/(P2+P3)" 这种
      rstStr.replace(QStringLiteral("P1"), EnumMappings::toText(sub->m_p1));
      rstStr.replace(QStringLiteral("P2"), EnumMappings::toText(sub->m_p2));
      rstStr.replace(QStringLiteral("P3"), EnumMappings::toText(sub->m_p3));
      rstStr.replace(" ", "");
      resultLabels << rstStr;
    } else {
      resultLabels << QStringLiteral("--");
    }
    ui->tableViewResult->setColumnHidden(i, i >= subCount);
    ui->tableViewStatis->setRowHidden(i, i >= subCount);
  }
  for (int i = 0; i < kMaxUiPeaks; ++i)
    resultLabels << tr("%1 信号值").arg(EnumMappings::toText(static_cast<PeakType>(i)));
  m_resultModel->setHorizontalHeaderLabels(resultLabels);
  m_statisModel->setVerticalHeaderLabels(resultLabels);
  for (int i = kPeakResultOffset; i < kResultColumnCount; ++i) {
    const auto type = static_cast<PeakType>(i - kPeakResultOffset);
    const bool configured = std::any_of(ptr->m_peakPtrVect.begin(), ptr->m_peakPtrVect.end(),
        [type](const PeakPtr &peak) { return peak && peak->m_peakType == type; });
    ui->tableViewResult->setColumnHidden(i, !configured);
    ui->tableViewStatis->setRowHidden(i, !configured);
  }

  ui->listSlobIndex->blockSignals(true);
  ui->listSlobIndex->setCurrentRow(kAllSolubRow);
  ui->listSlobIndex->blockSignals(false);

  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  QMap<qint64, int> sampIndexById;
  for (int i = 0; i < ptr->m_sampTypePtrVect.size(); ++i) {
    const auto &stPtr = ptr->m_sampTypePtrVect.at(i);
    ui->listSampType->addItem(EnumMappings::toText(stPtr->m_sampType));
    sampIndexById.insert(stPtr->m_id, i);
  }
  ui->listSampType->setCurrentRow(ptr->m_sampTypePtrVect.isEmpty() ? -1 : 0);
  ui->listSampType->blockSignals(false);

  qx_query query;
  query.where("item_id").isEqualTo((int)ptr->m_id);
  QVector<RawDataPtr> rawDataVect;
  qx::dao::fetch_by_query(query, rawDataVect);
  for (const auto &rdPtr : rawDataVect) {
    const int sampIndex = sampIndexById.value(rdPtr->m_sampTypePtr->m_id, -1);
    if (sampIndex < 0)
      continue;
    rawDataMap[QString::number(sampIndex)].append(rdPtr);
  }

  ui->chartWgt->setPointCount(static_cast<int>(ptr->m_collectingPoints));
  ui->chartWgt->setPeakVect(ptr->m_peakPtrVect);
  ui->chartWgt->setPeakAlgor(static_cast<int>(ptr->m_peakAlgor));
  // m_signalAnalyzer.setPeakWindows(buildPeakWindows(ptr->m_peakPtrVect));
  this->onSwitchRawData();
}

bool MeasPageWgt::onLeave(EPageModel next) {
  Q_UNUSED(next)

  auto cleanUp = [this]() {
    disconnect(&DeviceServer::instance(), nullptr, this, nullptr);
    DataSrv::instance().rawDataMap().clear();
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
  for (auto rdPtrVect : DataSrv::instance().rawDataMap().values()) {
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
  const int sampTypeRow = ui->listSampType->currentRow();
  const int solubRow = ui->listSlobIndex->currentRow();
  if (ptr.isNull() || sampTypeRow < 0 ||
      sampTypeRow >= ptr->m_sampTypePtrVect.size() || solubRow < 0) {
    QMessageBox::critical(this, tr("错误"), tr("数据库错误！"));
    this->setEnabled(false);
    return;
  }
  this->setEnabled(true);

  // 移除老的数据
  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  // m_statisModel->removeRows(0, m_statisModel->rowCount());
  ui->chartWgt->removeAllRawData();

  // 设置新的数据
  const bool showAll = (solubRow == kAllSolubRow);
  const int solubIdx = solubRow - 1;
  const auto rawDataVect =
      DataSrv::instance().rawDataMap().value(QString::number(sampTypeRow));
  for (int i = 0; i < rawDataVect.size(); i++) {
    auto rdPtr = rawDataVect[i];
    if (showAll || rdPtr->m_solubIdx == solubIdx)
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

  ItemPtr itemPtr = DataSrv::instance().itemPtr();
  if (itemPtr.isNull())
    return;

  const uint32_t requestedPointCount =
      static_cast<uint32_t>(itemPtr->m_collectingPoints);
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
  if (sampTypeRow < 0 || sampTypeRow >= itemPtr->m_sampTypePtrVect.size() ||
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

  auto &rawDataVect =
      DataSrv::instance().rawDataMap()[QString::number(sampTypeRow)];

  RawDataPtr rdPtr(new RawDataPo);
  rdPtr->m_id = -1;
  rdPtr->m_rawData = encoded;
  rdPtr->m_itemPtr = itemPtr;
  rdPtr->m_solubIdx = solubIdx;
  rdPtr->m_subItemPtr.clear();
  rdPtr->m_sampTypePtr = itemPtr->m_sampTypePtrVect.at(sampTypeRow);
  rawDataVect.append(rdPtr);

  emit valueChange();

  if (ui->listSlobIndex->currentRow() == kAllSolubRow ||
      rdPtr->m_solubIdx == ui->listSlobIndex->currentRow() - 1) {
    this->appendRawData(rdPtr->m_rawData, rawDataVect.size() - 1);
  }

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

  m_resultModel->setHorizontalHeaderLabels(
      {"--", "--", "--", "C", "T1", "T2", "T3"});
  m_statisModel->setVerticalHeaderLabels(
      {"--", "--", "--", "C", "T1", "T2", "T3"});
  m_statisModel->setHorizontalHeaderLabels(
      {tr("平均值"), tr("标准差"), tr("变异系数")});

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

  // 4) 计算“最终结果 + C/T1/T2/T3”
  std::array<double, kResultColumnCount> results{};
  const int subCount =
      std::min(kMaxDisplaySubItems, itemPtr->m_subItemPtrVect.size());
  for (int i = 0; i < subCount; ++i) {
    auto ptr = itemPtr->m_subItemPtrVect.at(i);
    results[i] = m_signalAnalyzer.calcFinalResult(
        ptr->m_p1, ptr->m_p2, ptr->m_p3, ptr->m_formulaType);
  }

  results[kPeakResultOffset] = m_signalAnalyzer.peakResultBy(PeakType::PT_C);
  results[kPeakResultOffset + 1] =
      m_signalAnalyzer.peakResultBy(PeakType::PT_T1);
  results[kPeakResultOffset + 2] =
      m_signalAnalyzer.peakResultBy(PeakType::PT_T2);
  results[kPeakResultOffset + 3] =
      m_signalAnalyzer.peakResultBy(PeakType::PT_T3);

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

  // ---- 结果表：第0列=最终结果，其后 C/T1/T2/T3 ----
  QList<QStandardItem *> resultItems;
  resultItems.reserve(kResultColumnCount);
  for (int c = 0; c < kResultColumnCount; ++c) {
    auto *it = new QStandardItem();
    it->setData(results[std::size_t(c)], Qt::EditRole);
    it->setData(row, Qt::UserRole); // 同步删除时用
    resultItems.append(it);
  }
  m_resultModel->appendRow(resultItems);

  // ---- 曲线 + 峰位置（按照 Item 的峰配置顺序）----
  QVector<QPair<PeakType, quint16>> peakPosVect;
  peakPosVect.reserve(
      std::min<int>(itemPtr->m_peakPtrVect.size(), kMaxUiPeaks));
  for (const auto &p : itemPtr->m_peakPtrVect) {
    if (p.isNull())
      continue;
    const auto t = p->m_peakType;
    peakPosVect.append(qMakePair(t,
        static_cast<quint16>(m_signalAnalyzer.peakIndexBy(t))));
    if (peakPosVect.size() >= kMaxUiPeaks)
      break;
  }
  ui->chartWgt->appendRawData(signalVect, peakPosVect, removeBL);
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

  const auto igPtr = DataSrv::instance().itemPtr();
  if (igPtr.isNull()) {
    QMessageBox::warning(this, tr("警告"), tr("项目信息为空"));
    emit changeEnable(true);
    return;
  }

  if (!DeviceServer::instance().sendSignalAcq(
          client->ip, static_cast<uint32_t>(igPtr->m_collectingPoints),
          static_cast<uint32_t>(ui->sbxCount->value()),
          static_cast<uint32_t>(ui->sbxInterval->value() * 1000))) {
    QMessageBox::warning(this, tr("警告"), tr("发送测量命令失败"));
    emit changeEnable(true);
  }
}

void MeasPageWgt::on_btnClearAll_clicked() {
  auto rst = QMessageBox::question(this, tr(""),
                                   tr("你真的要删除当前表格的全部数据吗?"));
  if (rst == QMessageBox::No)
    return;

  const QString key = QString::number(ui->listSampType->currentRow());
  auto &rawDataMap = DataSrv::instance().rawDataMap();
  const int solubRow = ui->listSlobIndex->currentRow();
  if (solubRow == kAllSolubRow) {
    m_delRawDataVect.append(rawDataMap.take(key));
  } else {
    const int solubIdx = solubRow - 1;
    auto &rdVect = rawDataMap[key];
    for (int i = rdVect.size() - 1; i >= 0; i--) {
      if (rdVect[i]->m_solubIdx == solubIdx)
        m_delRawDataVect.append(rdVect.takeAt(i));
    }
    if (rdVect.isEmpty())
      rawDataMap.remove(key);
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

  auto &cache = DataSrv::instance().rawDataMap();
  const QString key = QString::number(ui->listSampType->currentRow());

  for (auto row : rows) {
    auto vectIdx =
        m_dataModel->data(m_dataModel->index(row, 0), Qt::UserRole).toInt();
    m_delRawDataVect.append(cache[key].takeAt(vectIdx));
  }
  if (cache[key].isEmpty())
    cache.remove(key);

  onSwitchRawData();

  emit valueChange();
}

void MeasPageWgt::on_btnClearAllData_clicked() {
  auto rst = QMessageBox::question(this, tr(""),
                                   tr("你真的要删除项目的所有实验数据吗?"));
  if (rst == QMessageBox::No)
    return;

  // 移除模型
  auto &rawDataMap = DataSrv::instance().rawDataMap();
  for (auto key : rawDataMap.keys()) {
    m_delRawDataVect.append(rawDataMap.take(key));
  }

  // 移除表格图表视图
  m_dataModel->removeRows(0, m_dataModel->rowCount());
  m_resultModel->removeRows(0, m_resultModel->rowCount());
  // m_statisModel->removeRows(0, m_statisModel->rowCount());
  ui->chartWgt->removeAllRawData();

  emit valueChange();
}

void MeasPageWgt::on_btnCalcResult_clicked() {
  const int nRowsRes = m_resultModel->rowCount();
  const auto nan = std::numeric_limits<double>::quiet_NaN();

  // 先清空统计表（防止残留）
  for (int r = 0; r < kResultColumnCount; ++r)
    for (int c = 0; c < 3; ++c)
      m_statisModel->setData(m_statisModel->index(r, c), QVariant());

  if (nRowsRes == 0)
    return; // 没数据就退

  for (int col = 0; col < kResultColumnCount; ++col) {
    if (ui->tableViewResult->isColumnHidden(col))
      continue;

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

void MeasPageWgt::on_btnExport_clicked() {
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

  const auto &cache = DataSrv::instance().rawDataMap();
  if (cache.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("当前没有数据可以导出！"));
    return;
  }

  SignalAnalyzer analyzer;
  setAnalyzerPeakInfoFromItem(analyzer, ptr);

  QString tableStr;

  QVector<int> exportCols;
  const int subCount =
      std::min(kMaxDisplaySubItems, ptr->m_subItemPtrVect.size());
  exportCols.reserve(subCount + kMaxUiPeaks);
  for (int i = 0; i < subCount; ++i)
    exportCols.append(i);
  for (int i = kPeakResultOffset; i < kResultColumnCount; ++i)
    exportCols.append(i);

  QStringList exportResultLabels;
  exportResultLabels.reserve(exportCols.size());
  for (int col : exportCols)
    exportResultLabels
        << m_resultModel->headerData(col, Qt::Horizontal).toString();

  // C/T1/T2/T3 原始峰高来自“未去本底原始曲线”上的峰顶 Y 值。
  // 只导出项目实际配置过的峰。
  std::array<bool, kMaxUiPeaks> configuredPeaks{};
  for (const auto &peak : ptr->m_peakPtrVect) {
    if (peak.isNull())
      continue;
    const int idx = static_cast<int>(peak->m_peakType);
    if (idx >= 0 && idx < kMaxUiPeaks)
      configuredPeaks[static_cast<std::size_t>(idx)] = true;
  }

  QStringList rawPeakLabels;
  for (int i = 0; i < kMaxUiPeaks; ++i) {
    if (configuredPeaks[static_cast<std::size_t>(i)])
      rawPeakLabels << tr("%1 原始峰高").arg(EnumMappings::toText(static_cast<PeakType>(i)));
  }

  auto makeSignalRow = [](int serialNumber, const uint16_t *signal,
                          std::size_t signalSize) {
    QStringList parts;
    parts.reserve(static_cast<int>(signalSize) + 1);
    parts << QString::number(serialNumber);
    for (std::size_t i = 0; i < signalSize; ++i)
      parts << QString::number(signal[i]);
    return parts;
  };

  const auto &sampTypes = ptr->m_sampTypePtrVect;
  for (int stIdx = 0; stIdx < sampTypes.size(); ++stIdx) {
    const auto &stPtr = sampTypes[stIdx];
    const auto rawVectAll = cache.value(QString::number(stIdx));
    if (rawVectAll.isEmpty())
      continue;

    QMap<int, QVector<RawDataPtr>> groupedBySolub;
    for (const auto &rdPtr : rawVectAll) {
      groupedBySolub[rdPtr->m_solubIdx].append(rdPtr);
    }

    for (auto it = groupedBySolub.cbegin(); it != groupedBySolub.cend(); ++it) {
      const int solubIdx = it.key();
      const auto &rawVect = it.value();
      if (rawVect.isEmpty())
        continue;

      QVector<QStringList> processedSignalRows;
      QVector<QStringList> rawSignalRows;
      QVector<std::array<double, kResultColumnCount>> resultRows;
      QVector<std::array<uint16_t, kMaxUiPeaks>> rawPeakRows;
      QVector<int> resultSerials;
      processedSignalRows.reserve(rawVect.size());
      rawSignalRows.reserve(rawVect.size());
      resultRows.reserve(rawVect.size());
      rawPeakRows.reserve(rawVect.size());
      resultSerials.reserve(rawVect.size());

      for (const auto &rdPtr : rawVect) {
        const QByteArray &rawData = rdPtr->m_rawData;
        if (rawData.size() <= 4)
          continue;

        const auto *bytes =
            reinterpret_cast<const uint8_t *>(rawData.constData() + 4);
        const std::size_t byteCount =
            static_cast<std::size_t>(rawData.size() - 4);

        if (!analyzer.findPeaksPos(bytes, byteCount))
          continue;
        if (!analyzer.calcPeaksResult(ptr->m_peakAlgor, ptr->m_isRemoveBase))
          continue;

        const int serialNumber = resultRows.size() + 1;

        uint16_t *processedSignal = nullptr;
        std::size_t processedSize = 0;
        analyzer.signalData(processedSignal, processedSize);
        if (!processedSignal || processedSize == 0)
          continue;
        processedSignalRows.append(
            makeSignalRow(serialNumber, processedSignal, processedSize));

        const uint16_t *rawSignal = nullptr;
        std::size_t rawSize = 0;
        analyzer.rawSignalData(rawSignal, rawSize);
        if (rawSignal && rawSize > 0)
          rawSignalRows.append(makeSignalRow(serialNumber, rawSignal, rawSize));

        std::array<double, kResultColumnCount> oneRow{};
        for (int siIdx = 0; siIdx < subCount; ++siIdx) {
          const auto &siPtr = ptr->m_subItemPtrVect[siIdx];
          oneRow[siIdx] = analyzer.calcFinalResult(
              siPtr->m_p1, siPtr->m_p2, siPtr->m_p3, siPtr->m_formulaType);
        }
        oneRow[kPeakResultOffset] = analyzer.peakResultBy(PeakType::PT_C);
        oneRow[kPeakResultOffset + 1] =
            analyzer.peakResultBy(PeakType::PT_T1);
        oneRow[kPeakResultOffset + 2] =
            analyzer.peakResultBy(PeakType::PT_T2);
        oneRow[kPeakResultOffset + 3] =
            analyzer.peakResultBy(PeakType::PT_T3);

        std::array<uint16_t, kMaxUiPeaks> rawPeaks{};
        for (int i = 0; i < kMaxUiPeaks; ++i) {
          if (!configuredPeaks[static_cast<std::size_t>(i)])
            continue;
          rawPeaks[static_cast<std::size_t>(i)] =
              analyzer.peakRawValueBy(static_cast<PeakType>(i));
        }

        resultRows.append(oneRow);
        rawPeakRows.append(rawPeaks);
        resultSerials.append(serialNumber);
      }

      if (resultRows.isEmpty())
        continue;

      tableStr += QString("%1 (%2)\n")
                      .arg(EnumMappings::toText(stPtr->m_sampType))
                      .arg(tr("溶液%1").arg(solubIdx + 1));

      if (ptr->m_isRemoveBase) {
        tableStr += tr("原始数据（去本底）\n");
        for (const auto &row : processedSignalRows) {
          tableStr += row.join(",");
          tableStr += "\n";
        }

        tableStr += tr("原始数据（未去本底）\n");
        for (const auto &row : rawSignalRows) {
          tableStr += row.join(",");
          tableStr += "\n";
        }
      } else {
        tableStr += tr("原始数据\n");
        for (const auto &row : rawSignalRows) {
          tableStr += row.join(",");
          tableStr += "\n";
        }
      }

      tableStr += tr("计算结果\n");
      QStringList resultHeader = exportResultLabels;
      resultHeader += rawPeakLabels;
      tableStr += ",";
      tableStr += resultHeader.join(",");
      tableStr += "\n";

      for (int r = 0; r < resultRows.size(); ++r) {
        const auto &row = resultRows.at(r);
        const auto &rawPeaks = rawPeakRows.at(r);
        QStringList rowParts;
        rowParts.reserve(1 + exportCols.size() + rawPeakLabels.size());
        rowParts << QString::number(resultSerials.value(r, r + 1));
        for (int col : exportCols)
          rowParts << QString::number(row[col], 'f', 5);
        for (int i = 0; i < kMaxUiPeaks; ++i) {
          if (configuredPeaks[static_cast<std::size_t>(i)])
            rowParts << QString::number(rawPeaks[static_cast<std::size_t>(i)]);
        }
        tableStr += rowParts.join(",");
        tableStr += "\n";
      }

      tableStr += tr("统计结果\n");
      tableStr += tr("项目,平均值,标准差,变异系数\n");

      const int nRows = resultRows.size();
      for (int col : exportCols) {
        double sum = 0.0;
        double sumSq = 0.0;
        for (int r = 0; r < nRows; ++r) {
          const double v = resultRows[r][col];
          sum += v;
          sumSq += v * v;
        }

        const double mean = sum / nRows;
        double var = 0.0;
        if (nRows > 1)
          var = (sumSq - sum * sum / nRows) / (nRows - 1);
        const double sd = std::sqrt(std::max(0.0, var));
        const double cv = (mean != 0.0)
                              ? sd / mean
                              : std::numeric_limits<double>::quiet_NaN();

        tableStr += m_resultModel->headerData(col, Qt::Horizontal).toString();
        tableStr += ",";
        tableStr += QString::number(mean, 'f', 5);
        tableStr += ",";
        tableStr += QString::number(sd, 'f', 5);
        tableStr += ",";
        tableStr += QString::number(cv, 'f', 5);
        tableStr += "\n";
      }

      tableStr += "\n";
    }
  }

  QFile file(fileName);
  if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    file.write(tableStr.toUtf8());
    file.close();
  }
}

void MeasPageWgt::on_commandLinkButton_clicked() {
  // todo
}