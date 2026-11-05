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
#include "database/po/BindingPo.h"
#include "database/po/FittingPo.h"
#include "database/po/RangeProfilePo.h"
#include "database/calibfit/result/ResultEngine.hpp"
#include "database/show/PoEnumMappings.h"
#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "middle/delegate/DoubleSpinBoxDelegate.h"
#include "middle/service/DataSrv.h"
#include "middle/service/SignalExport.h"
#include "public/network/DeviceServer.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "ui_MeasPageWgt.h"

namespace {

constexpr int kMaxUiPeaks = static_cast<int>(kMaxPeaks);
constexpr int kMaxDisplaySubItems = kMaxSubItems;
constexpr int kPeakResultOffset = kMaxDisplaySubItems;
constexpr int kConcentrationOffset = kPeakResultOffset + kMaxUiPeaks;
constexpr int kInterpretationOffset = kConcentrationOffset + kMaxDisplaySubItems;
constexpr int kResultColumnCount = kInterpretationOffset + kMaxDisplaySubItems;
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
  for (int i = 0; i < kMaxDisplaySubItems; ++i)
    resultLabels << (i < subCount ? tr("%1 浓度").arg(ptr->m_subItemPtrVect[i]->m_name)
                                 : QStringLiteral("--"));
  for (int i = 0; i < kMaxDisplaySubItems; ++i)
    resultLabels << (i < subCount ? tr("%1 结论").arg(ptr->m_subItemPtrVect[i]->m_name)
                                 : QStringLiteral("--"));
  m_resultModel->setHorizontalHeaderLabels(resultLabels);
  m_statisModel->setVerticalHeaderLabels(resultLabels);
  for (int i = kPeakResultOffset; i < kConcentrationOffset; ++i) {
    const auto type = static_cast<PeakType>(i - kPeakResultOffset);
    const bool configured = std::any_of(ptr->m_peakPtrVect.begin(), ptr->m_peakPtrVect.end(),
        [type](const PeakPtr &peak) { return peak && peak->m_peakType == type; });
    ui->tableViewResult->setColumnHidden(i, !configured);
    ui->tableViewStatis->setRowHidden(i, !configured);
  }
  for (int i = 0; i < kMaxDisplaySubItems; ++i) {
    ui->tableViewResult->setColumnHidden(kConcentrationOffset + i, i >= subCount);
    ui->tableViewResult->setColumnHidden(kInterpretationOffset + i, i >= subCount);
    ui->tableViewStatis->setRowHidden(kConcentrationOffset + i, i >= subCount);
    ui->tableViewStatis->setRowHidden(kInterpretationOffset + i, true);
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
  on_btnCalcResult_clicked();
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
    on_btnCalcResult_clicked();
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
  const auto item = DataSrv::instance().itemPtr();
  if (!item) {
    row.analysis.error = "missing_item";
    return row;
  }
  setAnalyzerPeakInfoFromItem(m_signalAnalyzer, item);
  const auto bytes = rawData.mid(4);
  if (m_signalAnalyzer.findPeaksPos(
          reinterpret_cast<const uint8_t *>(bytes.constData()),
          static_cast<std::size_t>(bytes.size())))
    m_signalAnalyzer.calcPeaksResult(item->m_peakAlgor, item->m_isRemoveBase);
  row.analysis = m_signalAnalyzer.analysis();
  if (!row.analysis.complete) {
    row.analysis.algorithm = item->m_peakAlgor;
    row.analysis.removeBaseline = item->m_isRemoveBase;
  }
  if (sampleIndex < 0) sampleIndex = ui->listSampType->currentRow();
  SampTypePtr sample;
  if (sampleIndex >= 0 && sampleIndex < item->m_sampTypePtrVect.size())
    sample = item->m_sampTypePtrVect[sampleIndex];
  const auto same = [](const auto &a, const auto &b) {
    return a && b && (a == b ||
        (a->m_id > 0 && b->m_id > 0 && a->m_id == b->m_id));
  };
  for (int i = 0;
       i < std::min(kMaxDisplaySubItems, item->m_subItemPtrVect.size()); ++i) {
    const auto &sub = item->m_subItemPtrVect[i];
    const auto formula =
        sub ? m_signalAnalyzer.evaluateFormula(sub->m_p1, sub->m_p2, sub->m_p3,
                                               sub->m_formulaType)
            : FormulaCalculation{};
    row.formulas.append(formula);
    row.resultCells[i] = formula.result;
    calibfit::result::Result result;
    QString conclusion = tr("无效信号");
    if (sub && sample && formula.error.empty() &&
        row.analysis.complete && std::isfinite(formula.result)) {
      BindingPtr selected;
      for (const auto &binding : item->m_bindingPtrVect)
        if (binding && same(binding->m_subItemPtr, sub) &&
            same(binding->m_sampTypePtr, sample)) {
          selected = binding;
          break;
        }
      if (!selected || !selected->m_fittingPtr ||
          !selected->m_rangeProfilePtr) {
        result.status = calibfit::result::Status::InvalidCurve;
        conclusion = tr("未配置标曲");
      } else {
        const auto model = selected->m_fittingPtr->toCalibModel();
        if (model) {
          std::array<calibfit::result::Range, 6> ranges{};
          const auto &config = selected->m_rangeProfilePtr->m_rangePtrVect;
          if (config.size() > 0 && config.size() <= int(ranges.size())) {
            bool valid = true;
            for (int j = 0; j < config.size(); ++j) {
              if (!config[j]) { valid = false; break; }
              ranges[j] = {config[j]->m_minValue, config[j]->m_maxValue,
                           static_cast<int32_t>(config[j]->m_resultCode)};
            }
            if (valid) {
              result = calibfit::result::evaluate(
                  *model, formula.result,
                  selected->m_fittingPtr->m_lineMin,
                  selected->m_fittingPtr->m_lineMax,
                  ranges.data(), static_cast<std::size_t>(config.size()));
              if (result.status == calibfit::result::Status::Valid &&
                  result.matchedRange >= 0) {
                const auto &chosen = config[result.matchedRange];
                if (!chosen->m_label.isEmpty()) {
                  conclusion = chosen->m_label;
                } else {
                  switch (result.interpretationCode) {
                    case 0: conclusion = tr("正常"); break;
                    case 1: conclusion = tr("偏低"); break;
                    case 2: conclusion = tr("偏高"); break;
                    case 3: conclusion = tr("阴性"); break;
                    case 4: conclusion = tr("阳性"); break;
                    case 5: conclusion = tr("临界"); break;
                    default: conclusion = tr("未指定结论"); break;
                  }
                }
              }
            } else {
              result.status = calibfit::result::Status::InvalidCurve;
            }
          } else {
            result.status = calibfit::result::Status::InvalidCurve;
          }
        } else {
          result.status = calibfit::result::Status::InvalidCurve;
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
        result.status == calibfit::result::Status::Valid
            ? result.concentration : kInvalidSignalResult;
  }
  if (row.analysis.complete)
    for (int i = 0; i < kMaxUiPeaks; ++i)
      row.resultCells[kPeakResultOffset + i] =
          m_signalAnalyzer.peakResultBy(static_cast<PeakType>(i));
  return row;
}

void MeasPageWgt::appendRawData(QByteArray rawData, int row) {
  const auto computed = computeRawData(rawData);
  QList<QStandardItem *> dataItems;
  for (uint16_t value : computed.analysis.raw) {
    auto *item = new QStandardItem();
    item->setData(int(value), Qt::EditRole);
    item->setData(row, Qt::UserRole);
    dataItems.append(item);
  }
  if (dataItems.isEmpty()) {
    auto *item = new QStandardItem(QStringLiteral("N/A"));
    item->setData(row, Qt::UserRole);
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
    item->setData(row, Qt::UserRole);
    const int column = resultItems.size();
    item->setToolTip(SignalExport::number(value));
    if (column >= kConcentrationOffset && column < kInterpretationOffset) {
      const int sub = column - kConcentrationOffset;
      if (sub < computed.concentrations.size()) {
        const auto &result = computed.concentrations[sub];
        if (result.status == calibfit::result::Status::AboveMeasuringRange)
          item->setData(tr(">%1").arg(result.concentration, 0, 'g', 8), Qt::EditRole);
        else if (result.status == calibfit::result::Status::BelowMeasuringRange)
          item->setData(tr("<%1").arg(result.concentration, 0, 'g', 8), Qt::EditRole);
        item->setToolTip(computed.conclusions.value(sub));
      }
    } else if (column >= kInterpretationOffset) {
      item->setData(computed.conclusions.value(column - kInterpretationOffset),
                    Qt::EditRole);
      item->setToolTip(computed.conclusions.value(column - kInterpretationOffset));
    }
    if (column < computed.formulas.size() &&
        !computed.formulas[column].error.empty())
      item->setToolTip(
          QString::fromStdString(computed.formulas[column].error));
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
  ui->chartWgt->removeAllRawData();
  on_btnCalcResult_clicked();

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
  ui->chartWgt->removeAllRawData();
  on_btnCalcResult_clicked();

  emit valueChange();
}

void MeasPageWgt::on_btnCalcResult_clicked() {
  for (int col = 0; col < kResultColumnCount; ++col) {
    if (col >= kInterpretationOffset || ui->tableViewResult->isColumnHidden(col))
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

bool MeasPageWgt::exportData(const QString &filePath,
                             QString *errorMessage) {
  const auto item = DataSrv::instance().itemPtr();
  if (!item) {
    if (errorMessage)
      *errorMessage = tr("项目数据为空");
    return false;
  }
  struct Group {
    QString name;
    QVector<RawDataPtr> data;
    int sampleIndex;
  };
  QVector<Group> groups;
  const auto &cache = DataSrv::instance().rawDataMap();
  for (int i = 0; i < item->m_sampTypePtrVect.size(); ++i) {
    const auto &sample = item->m_sampTypePtrVect[i];
    const auto name = sample ? EnumMappings::toText(sample->m_sampType)
                             : QStringLiteral("N/A");
    QMap<int, QVector<RawDataPtr>> solutions;
    for (const auto &raw : cache.value(QString::number(i)))
      if (raw)
        solutions[raw->m_solubIdx].append(raw);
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
  for (int i = 0;
       i < std::min(kMaxDisplaySubItems, item->m_subItemPtrVect.size()); ++i) {
    const auto &sub = item->m_subItemPtrVect[i];
    if (!sub)
      continue;
    labels << sub->m_name + ":" +
                  m_resultModel->headerData(i, Qt::Horizontal).toString();
    columns << i;
  }
  std::array<bool, kMaxPeaks> configured{};
  for (const auto &peak : item->m_peakPtrVect) {
    if (!peak)
      continue;
    const int index = static_cast<int>(peak->m_peakType);
    if (index >= 0 && index < kMaxUiPeaks)
      configured[index] = true;
  }
  for (int i = 0; i < kMaxUiPeaks; ++i)
    if (configured[i]) {
      labels << tr("%1 信号值").arg(EnumMappings::toText(static_cast<PeakType>(i)));
      columns << kPeakResultOffset + i;
    }
  for (int i = 0;
       i < std::min(kMaxDisplaySubItems, item->m_subItemPtrVect.size()); ++i) {
    labels << item->m_subItemPtrVect[i]->m_name + ":" + tr("浓度");
    columns << kConcentrationOffset + i;
  }
  const auto statisticsLabels = labels;
  for (int i = 0; i < kMaxUiPeaks; ++i)
    if (configured[i])
      labels << tr("%1 原始峰高").arg(EnumMappings::toText(static_cast<PeakType>(i)));

  return SignalExport::save(filePath, [&](QTextStream &stream) {
    for (const auto &group : groups) {
      SignalExport::row(stream, {group.name});
      QVector<SignalAnalysis> analyses;
      SignalExport::Rows results;
      for (const auto &raw : group.data) {
        auto computed = computeRawData(raw->m_rawData, group.sampleIndex);
        QVector<double> values;
        for (int column : columns)
          values << computed.resultCells[column];
        for (int i = 0; i < kMaxUiPeaks; ++i)
          if (configured[i]) {
            const auto &peaks = computed.analysis.peaks;
            const auto peak = std::find_if(
                peaks.begin(), peaks.end(), [i](const PeakAnalysis &p) {
                  return static_cast<int>(p.config.type) == i && p.calculated;
                });
            values << (peak == peaks.end() ? kInvalidSignalResult : peak->peakRaw);
          }
        results.append(std::move(values));
        analyses.append(std::move(computed.analysis));
      }
      if (item->m_isRemoveBase) {
        SignalExport::signalTable(stream, tr("原始数据（未去本底）"), analyses);
        SignalExport::signalTable(stream, tr("原始数据（去本底）"), analyses, true);
      } else {
        SignalExport::signalTable(stream, tr("原始数据"), analyses);
      }
      SignalExport::results(stream, tr("计算结果"), labels, results);
      SignalExport::statisticsTable(stream, statisticsLabels, results);
    }
  }, errorMessage);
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

void MeasPageWgt::on_commandLinkButton_clicked() {
  // todo
}
