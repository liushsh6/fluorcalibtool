#include "MeasPageWgt.h"

#include <QFileDialog>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QScrollBar>
#include <QStandardItem>
#include <QValueAxis>
#include <array>
#include <cmath>

#include "Database/Po/SampTypePo.h"
#include "Database/calibfit/Fluor/SignalAnalyzer.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "NetWork/Protocol/ContiMeas.h"
#include "Public/NetWork/TcpSocket.h"
#include "ui_MeasPageWgt.h"

static const QMap<CalculateType, QString> s_calStrHash{
    {CalculateType::CT_X1, "X1"},       {CalculateType::CT_X2, "X2"},
    {CalculateType::CT_X1_X2, "X1/X2"}, {CalculateType::CT_X2_X1, "X2/X1"},
    {CalculateType::CT_X3, "X3"},       {CalculateType::CT_X1_X3, "X1/X3"},
    {CalculateType::CT_X2_X3, "X2/X3"}, {CalculateType::CT_X3_X1, "X3/X1"},
    {CalculateType::CT_X3_X2, "X3/X2"}, {CalculateType::CT_X4, "X4"},
    {CalculateType::CT_X1_X4, "X1/X4"}, {CalculateType::CT_X2_X4, "X2/X4"},
    {CalculateType::CT_X3_X4, "X3/X4"}, {CalculateType::CT_X4_X1, "X4/X1"},
    {CalculateType::CT_X4_X2, "X4/X2"}, {CalculateType::CT_X4_X3, "X4/X3"}};

namespace {

SignalAnalyzer::PeakWindowArray buildPeakWindows(const PeakPtrVect &peakVect) {
  SignalAnalyzer::PeakWindowArray windows{};
  for (const auto &peak : peakVect) {
    if (peak.isNull())
      continue;
    const auto idx = static_cast<std::size_t>(peak->m_peakType);
    if (idx >= windows.size())
      continue;
    auto &slot = windows[idx];
    slot.active = true;
    slot.start = peak->m_startPos;
    slot.end = peak->m_endPos;
    slot.width = peak->m_number;
  }
  return windows;
}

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
  m_signalAnalyzer.setPeakWindows(buildPeakWindows(ptr->m_peakPtrVect));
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
    QMessageBox::critical(this, tr("错误"), "数据库错误！");
    this->setEnabled(false);
    return;
  }
  this->setEnabled(true);

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
  // int solubIdx = ui->cbbSolNo->currentIndex() ;

  m_resultModel->setHeaderData(0, Qt::Horizontal,
                               s_calStrHash[subItem->m_calcType]);
  m_statisModel->setHeaderData(0, Qt::Vertical,
                               s_calStrHash[subItem->m_calcType]);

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
      this->appendRawData(rdPtr->m_rawData, subItem->m_calcType, i);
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
    // ui->tableViewResult->selectRow(index.row());
  }
  for (QModelIndex index : deselected.indexes()) {
    QItemSelection itemSelection;
    selectionModel->select(index, QItemSelectionModel::Deselect |
                                      QItemSelectionModel::Rows);
    // ui->tableViewResult->selectRow(index.row());
  }
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &MeasPageWgt::onSelectModel);
}

void MeasPageWgt::frameReady(TcpSocket::EventType event,
                             Instruction instruction, QByteArray data) {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
  int solubIdx = ui->cbbSolNo->currentIndex();

  if (event == TcpSocket::DE_Timeout)
    return;

  if (instruction == Instruction::ContinuousMeasure) {
    const QString key = rawDataIndex(subItemRow, sampTypeRow);
    auto &rawDataVect = rawDataCache()[key];

    ContiMeasRpy rpy;
    if (rpy.jsonFrom(data)) {
      RawDataPtr rdPtr(new RawDataPo);
      rdPtr->m_id = -1;
      rdPtr->m_rawData = rpy.m_data;
      rdPtr->m_itemPtr = ptr;
      rdPtr->m_solubIdx = solubIdx;
      rdPtr->m_subItemPtr = subItem;
      rdPtr->m_sampTypePtr = sampType;
      rawDataVect.append(rdPtr);

      emit valueChange();

      if (rdPtr->m_solubIdx == ui->cbbSolNo->currentIndex() ||
          ui->cbxSlobShowAll->isChecked())
        this->appendRawData(rdPtr->m_rawData, subItem->m_calcType,
                            rawDataVect.size() - 1);
    }
  }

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
  ui->tableViewResult->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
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

void MeasPageWgt::appendRawData(QByteArray rawData, CalculateType calcType,
                                int row) {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  auto samples = decodeRawSignal(rawData);
  auto peakView = m_signalAnalyzer.findPeaks(samples.data(), samples.size(),
                                             ptr->m_isRemoveBase);
  auto peakResultView = m_signalAnalyzer.calcPeakResult(ptr->m_peakAlgor);
  std::vector<double> resultVect(peakResultView.data,
                                 peakResultView.data + peakResultView.size);
  resultVect.insert(resultVect.begin(),
                    m_signalAnalyzer.calcFinalResult(calcType));

  // 原始数据表格
  QList<QStandardItem *> dataItems;
  auto rawView = m_signalAnalyzer.rawSignalView();
  for (std::size_t i = 0; i < rawView.size; ++i) {
    const uint16_t val = rawView.data[i];
    auto *item = new QStandardItem();
    item->setData(val, Qt::EditRole);
    item->setData(row, Qt::UserRole);
    dataItems.append(item);
  }
  m_dataModel->appendRow(dataItems);

  // 结果表格
  QList<QStandardItem *> resultItems;
  for (auto val : resultVect) {
    auto *item = new QStandardItem();
    item->setData(val, Qt::EditRole);
    item->setData(row, Qt::UserRole);
    resultItems.append(item);
  }
  m_resultModel->appendRow(resultItems);

  // 图表显示
  std::vector<uint16_t> rawVec(rawView.data, rawView.data + rawView.size);
  std::vector<uint16_t> peakVec(peakView.data, peakView.data + peakView.size);
  ui->chartWgt->appendRawData(rawVec, peakVec, m_signalAnalyzer.maxSignal());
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
        stPtr.isNull() ? QString() : enumToUiString(stPtr->m_sampType);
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
  ContiMeasRqs rqs;
  rqs.m_count = igPtr->m_collectingPoints;
  rqs.m_times = ui->sbxCount->value();
  rqs.m_interval = ui->sbxInterval->value();
  TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure, rqs.toJson());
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

  // 计算每个浓度的数据
  auto key = rawDataIndex();
  auto vect = rawDataCacheConst().value(key);

  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  auto subItem = ptr->m_subItemPtrVect[subItemRow];

  QMap<int, std::pair<int, double>> stat;
  for (auto rPtr : vect) {
    auto samples = decodeRawSignal(rPtr->m_rawData);
    m_signalAnalyzer.findPeaks(samples.data(), samples.size(),
                               ptr->m_isRemoveBase);
    m_signalAnalyzer.calcPeakResult(ptr->m_peakAlgor);
    double rst = m_signalAnalyzer.calcFinalResult(subItem->m_calcType);

    // 累加
    auto &bucket = stat[rPtr->m_solubIdx];
    bucket.first += 1;
    bucket.second += rst;
  }

  QVariantList avgList;
  for (auto it = stat.cbegin(); it != stat.cend(); ++it) {
    double avg = it.value().second / it.value().first;
    avgList << avg; // key 已按升序遍历
  }

  avgList << ui->listSubItem->currentRow() << ui->listSampType->currentRow();

  emit switchPage(EFitting, avgList);
}

void MeasPageWgt::on_btnExport_clicked() {
  auto fileName = QFileDialog::getSaveFileName(
      this, QDir::homePath(), ("fluor_measure_table.csv"), "*.csv");
  if (fileName.isEmpty())
    return;

  ItemPtr ptr = DataSrv::instance().itemPtr();

  SignalAnalyzer analyzer;
  analyzer.setPeakWindows(buildPeakWindows(ptr->m_peakPtrVect));

  QString tableStr;
  QStringList resultLabelList{"--", "X1", "X2", "X3", "X4"};
  const bool exportAllSolub = ui->cbxSlobShowAll->isChecked();
  const int selectedSolub = ui->cbbSolNo->currentIndex();
  for (int siIdx = 0; siIdx < ptr->m_subItemPtrVect.size(); ++siIdx) {
    const auto &siPtr = ptr->m_subItemPtrVect[siIdx];
    if (siPtr.isNull())
      continue;
    resultLabelList[0] = s_calStrHash[siPtr->m_calcType];

    const auto &sampTypesIter = ptr->m_sampTypePtrVect;
    for (int stIdx = 0; stIdx < sampTypesIter.size(); ++stIdx) {
      const auto &stPtr = sampTypesIter[stIdx];
      if (stPtr.isNull())
        continue;
      const QString key = rawDataIndex(siIdx, stIdx);
      if (!rawDataCacheConst().contains(key))
        continue;

      const auto rawVectAll = rawDataCacheConst().value(key);
      if (rawVectAll.isEmpty())
        continue;

      QMap<int, QVector<RawDataPtr>> groupedBySolub;
      for (auto rdPtr : rawVectAll) {
        groupedBySolub[rdPtr->m_solubIdx].append(rdPtr);
      }

      for (auto it = groupedBySolub.cbegin(); it != groupedBySolub.cend();
           ++it) {
        const int solubIdx = it.key();
        if (!exportAllSolub && solubIdx != selectedSolub)
          continue;

        const auto &rawVect = it.value();
        if (rawVect.isEmpty())
          continue;

        tableStr += QString("%1-%2 (%3)\n%4\n,")
                        .arg(siPtr->m_name)
                        .arg(enumToUiString(stPtr->m_sampType))
                        .arg(tr("溶液%1").arg(solubIdx + 1))
                        .arg(tr("原始数据"));

        // 原始数据
        QVector<std::vector<double>> resultVectVect;
        for (auto rdPtr : rawVect) {
          auto samples = decodeRawSignal(rdPtr->m_rawData);
          auto peakView = analyzer.findPeaks(samples.data(), samples.size(),
                                             ptr->m_isRemoveBase);
          auto resultView = analyzer.calcPeakResult(ptr->m_peakAlgor);
          std::vector<double> resultVect(resultView.data,
                                         resultView.data + resultView.size);
          resultVect.insert(resultVect.begin(),
                            analyzer.calcFinalResult(siPtr->m_calcType));
          QStringList parts;
          auto analyzerRaw = analyzer.rawSignalView();
          parts.reserve(static_cast<int>(analyzerRaw.size));
          for (std::size_t i = 0; i < analyzerRaw.size; ++i)
            parts << QString::number(analyzerRaw.data[i]);
          tableStr += parts.join(",");
          tableStr += "\n,";
          resultVectVect.append(std::move(resultVect));
        }
        tableStr.chop(1);

        // 计算结果
        tableStr += tr("计算结果\n,");
        tableStr += resultLabelList.join(",");
        tableStr += "\n,";
        for (auto resultVect : resultVectVect) {
          for (auto result : resultVect) {
            tableStr += QString::number(result);
            tableStr += ",";
          }
          tableStr.chop(1);
          tableStr += "\n,";
        }
        tableStr += "\n";
      }
    }
  }

  QFile file(fileName);
  if (file.open(QIODevice::WriteOnly)) {
    file.write(tableStr.toUtf8());
  }
  file.close();
}
