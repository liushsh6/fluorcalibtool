#include "CalibPageWgt.h"

#include <QBuffer>
#include <QColor>
#include <QDataStream>
#include <QImage>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QPalette>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QValueAxis>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "database/po/FittPointPo.h"
#include "widgets/dialog/SegmentConfigDlg.h"
#include "widgets/page/SegmentFitStatus.h"
#include "database/po/PoCleanup.h"
#include "database/show/PoEnumMappings.h"
#include "database/calibfit/iface/ModelAdapters.hpp"
#include "middle/delegate/DoubleSpinBoxDelegate.h"
#include "middle/service/DataSrv.h"
#include "ui_CalibPageWgt.h"

namespace {
struct AlgoMeta {
  const char *label;
  const char *icon;
  calibfit::FittingAlgo algo;
  bool requireFluor;
};

constexpr double kDefaultLineMin = 0.0;
constexpr double kDefaultLineMax = 100.0;

// Reject half-filled/invalid rows; (0,0) is a legitimate calibrator.
bool readCalibrationPoints(const QStandardItemModel *model,
                           std::vector<double>& xs,std::vector<double>& ys) {
  xs.clear();ys.clear();
  for (int row=0;row<model->rowCount();++row) {
    const QVariant xv=model->data(model->index(row,0),Qt::EditRole);
    const QVariant yv=model->data(model->index(row,1),Qt::EditRole);
    const bool blankX=!xv.isValid()||xv.toString().trimmed().isEmpty();
    const bool blankY=!yv.isValid()||yv.toString().trimmed().isEmpty();
    if(blankX&&blankY) continue;
    if(blankX||blankY) return false;
    bool okX=false,okY=false;
    const double x=xv.toDouble(&okX),y=yv.toDouble(&okY);
    if(!okX||!okY||!std::isfinite(x)||!std::isfinite(y)) return false;
    xs.push_back(x);ys.push_back(y);
  }
  return true;
}



static const AlgoMeta kAlgoMeta[] = {
    {QT_TRANSLATE_NOOP("CalibPageWgt", "1.直线拟合"), "1.line.svg",
     calibfit::FittingAlgo::Linear, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "2.对数拟合"), "11.logarithm.svg",
     calibfit::FittingAlgo::Log, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "3.指数拟合"), "13.exponentail.svg",
     calibfit::FittingAlgo::Exp, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "4.幂函数拟合"), "12.power.svg",
     calibfit::FittingAlgo::Power, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "5.希尔曲线拟合"), "14.hill.svg",
     calibfit::FittingAlgo::Hill, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "6.逻辑斯蒂3参数"), "9.logistic.svg",
     calibfit::FittingAlgo::Logist3P, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "7.逻辑斯蒂4参数"), "4.log4p.svg",
     calibfit::FittingAlgo::Logist4P, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "8.逻辑斯蒂5参数"), "5.log5p.svg",
     calibfit::FittingAlgo::Logist5P, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "9.指数5参数"), "6.exp5p.svg",
     calibfit::FittingAlgo::Exp5P, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "10.四参数增长模型"),
     "10.MMFModel.svg", calibfit::FittingAlgo::MMF, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "11.三次样条"), "3.spline.svg",
     calibfit::FittingAlgo::SplineCubic, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "12.分段线性"), "7.multiline.svg",
     calibfit::FittingAlgo::MultiLine, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "13.分段多项式"), "2.poly.svg",
     calibfit::FittingAlgo::Poly, false},
};

QPixmap themedFormulaPixmap(const QString &iconName, ThemeMode theme) {
  if (iconName.isEmpty())
    return QPixmap();
  QPixmap pixmap(QStringLiteral(":/Res/calibfit/%1").arg(iconName));
  if (pixmap.isNull() || theme != ThemeMode::VsDark)
    return pixmap;

  QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
  for (int y = 0; y < image.height(); ++y) {
    QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
    for (int x = 0; x < image.width(); ++x) {
      QColor c = QColor::fromRgba(line[x]);
      if (c.alpha() == 0)
        continue;
      c.setRed(255);
      c.setGreen(255);
      c.setBlue(255);
      line[x] = c.rgba();
    }
  }
  return QPixmap::fromImage(image);
}

void bindPointsToFitting(const FittingPtr &fitting) {
  if (!fitting)
    return;
  for (auto &point : fitting->m_fittingPointVect) {
    if (!point)
      continue;
    point->m_fittingPtr = fitting;
  }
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

void ensureFittingCache(const ItemPtr &item) {
  auto &srv = DataSrv::instance();
  auto &cache = srv.fittingMap();
  if (!cache.isEmpty())
    return;

  const auto fits = DataSrv::fetchCalibrations(item);
  for (const auto &fit : fits) {
    if (!fit || fit->m_subItemPtr.isNull() || fit->m_sampTypePtr.isNull())
      continue;
    bindPointsToFitting(fit);
    const int subIndex = findSubItemIndex(item, fit->m_subItemPtr);
    const int sampIndex = findSampTypeIndex(item, fit->m_sampTypePtr);
    if (subIndex < 0 || sampIndex < 0)
      continue;
    const QString key = makeIndexKey(subIndex, sampIndex);
    cache.insert(key, fit);
  }
}

} // namespace

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);

  this->initUi();
  this->initModel();
}

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::applyTheme(ThemeMode theme) {
  IPageWidget::applyTheme(theme);
  m_themeMode = theme;
  ui->wgtGraphics->applyTheme(theme);
  updateParameterPalette();

  auto index = ui->cbbFittingAlgo->currentIndex();
  if (index < 0 || index >= m_algoOptions.size())
    return;
  const auto &opt = m_algoOptions[index];
  updateFormulaPixmap(opt.iconName);
}

void CalibPageWgt::updateFormulaPixmap(QString currentFormulaIcon) {
  if (currentFormulaIcon.isEmpty()) {
    ui->lblFunc->clear();
    return;
  }
  const QPixmap pixmap = themedFormulaPixmap(currentFormulaIcon, m_themeMode);
  if (pixmap.isNull()) {
    ui->lblFunc->clear();
  } else {
    ui->lblFunc->setPixmap(pixmap);
  }
}

void CalibPageWgt::updateParameterPalette() {
  if (!ui || !ui->textBrowser)
    return;

  QPalette pal = ui->textBrowser->palette();
  if (m_themeMode == ThemeMode::VsDark) {
    pal.setColor(QPalette::Base, QColor("#1e1e1e"));
    pal.setColor(QPalette::Text, QColor("#ffffff"));
    pal.setColor(QPalette::Link, QColor("#3daee9"));
    pal.setColor(QPalette::Highlight, QColor("#007acc"));
    pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    ui->textBrowser->setStyleSheet(
        "QTextBrowser { background-color: #1e1e1e; color: #ffffff; "
        "border: 1px solid #3f3f46; }");
  } else {
    pal.setColor(QPalette::Base, QColor("#ffffff"));
    pal.setColor(QPalette::Text, QColor("#000000"));
    pal.setColor(QPalette::Link, QColor("#2677c0"));
    pal.setColor(QPalette::Highlight, QColor("#3399ff"));
    pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    ui->textBrowser->setStyleSheet(
        "QTextBrowser { background-color: #ffffff; color: #000000; "
        "border: 1px solid #d0d0d0; }");
  }
  ui->textBrowser->setPalette(pal);
  ui->textBrowser->viewport()->setPalette(pal);
}

void CalibPageWgt::onEnter(EPageModel) {
  m_removedPoints.clear();
  m_segmentBreakpoints.clear();
  m_polyDegrees.clear();
  m_splineAuto.clear();
  auto &srv = DataSrv::instance();
  // 1.初始化界面选择
  ItemPtr ptr = srv.itemPtr();
  this->initAlgo(ptr->m_deviceType);
  ensureFittingCache(ptr);

  this->populateSubItemList(ptr, 0);
  this->populateSampTypeList(ptr, 0);

  this->onSwitchFitting();
}

void CalibPageWgt::onEnter(EPageModel epm, QVariant var) {
  Q_UNUSED(epm)

  QVariantList varList = var.toList();
  if (varList.size() < 2) {
    QMessageBox::warning(this, tr("错误"), tr("数据格式错误！"));
    return;
  }

  // 最后两个是 subItemRow / sampTypeRow
  int siRow = varList.takeLast().toInt(); // sampTypeRow
  int stRow = varList.takeLast().toInt(); // subItemRow

  // 选中实验中选中的项目和样本
  m_removedPoints.clear();
  m_segmentBreakpoints.clear();
  m_polyDegrees.clear();
  m_splineAuto.clear();
  auto &srv = DataSrv::instance();
  ItemPtr ptr = srv.itemPtr();
  this->initAlgo(ptr->m_deviceType);
  ensureFittingCache(ptr);
  this->populateSubItemList(ptr, stRow);
  this->populateSampTypeList(ptr, siRow);

  // 仅清空拟合参数，让页面不再显示旧拟合结果
  FittingPtr fitting = currentFittingPtr();
  if (!fitting.isNull()) {
    fitting->m_calibPara.clear();
  }

  // 用当前缓存的定标点刷新表格 (X, Y)
  this->onSwitchFitting();

  // 用测量统计结果覆盖 Y 列（反应度）
  const int rowCount = m_calibModel->rowCount();
  const int valueCount = varList.size();
  for (int i = 0; i < rowCount && i < valueCount; ++i) {
    m_calibModel->setData(m_calibModel->index(i, 1), varList[i]);
  }

  // 如果你希望多出来的行 Y 全清 0，也可以加上这一段：
  for (int i = valueCount; i < rowCount; ++i) {
    m_calibModel->setData(m_calibModel->index(i, 1), QVariant());
  }

  // 此时：
  //  - X：保留原先的浓度（来自数据库里的定标点）
  //  - Y：替换成当前测量统计值
  //  - 拟合参数为空，曲线/偏差等都被清空，等你重新“拟合”后再生成新的参数
}

bool CalibPageWgt::onLeave(EPageModel next) {
  Q_UNUSED(next)
  auto &fittingMap = DataSrv::instance().fittingMap();
  if (!isChangeData()) {
    // 使用PoCleanup正确处理循环引用
    for (auto it = fittingMap.begin(); it != fittingMap.end(); ++it) {
      PoCleanup::detachAndFree(it.value());
    }
    fittingMap.clear();
    m_segmentBreakpoints.clear();
    m_polyDegrees.clear();
    m_splineAuto.clear();
    return true;
  }

  QMessageBox msgBox(this);
  msgBox.setIcon(QMessageBox::Question);
  msgBox.setWindowTitle(tr("提示"));
  msgBox.setText(tr("是否保存更改？"));
  QPushButton *btnEdit =
      msgBox.addButton(tr("继续拟合"), QMessageBox::DestructiveRole);
  QPushButton *btnExit =
      msgBox.addButton(tr("放弃更改"), QMessageBox::RejectRole);
  QPushButton *btnSave =
      msgBox.addButton(tr("保存更改"), QMessageBox::AcceptRole);

  msgBox.setDefaultButton(btnSave);
  msgBox.exec();

  if (msgBox.clickedButton() == btnSave) {
    this->save(); // 执行保存逻辑
  } else if (msgBox.clickedButton() == btnExit) {
    this->giveUp(); // 退出而不保存
  } else if (msgBox.clickedButton() == btnEdit) {
    return false; // 不退出
  }

  // 使用PoCleanup正确处理循环引用
  for (auto it = fittingMap.begin(); it != fittingMap.end(); ++it) {
    PoCleanup::detachAndFree(it.value());
  }
  fittingMap.clear();
  m_segmentBreakpoints.clear();
  m_polyDegrees.clear();
  m_splineAuto.clear();

  return true;
}

void CalibPageWgt::save() {
  qx::QxSession session;

  FittPointPtrVect delPoints;
  for (auto it = m_removedPoints.begin(); it != m_removedPoints.end(); ++it) {
    for (const auto &pt : it.value()) {
      if (!pt.isNull() && pt->m_id != -1) {
        delPoints.append(pt);
      }
    }
  }
  if (!delPoints.isEmpty())
    session += qx::dao::destroy_by_id(delPoints);

  auto &fittingMap = DataSrv::instance().fittingMap();
  for (auto it = fittingMap.begin(); it != fittingMap.end(); ++it) {
    FittingPtr fitting = it.value();
    if (!fitting)
      continue;
    bindPointsToFitting(fitting);
    session += qx::dao::save_with_relation(QStringLiteral("list_fitting_point"),
                                           *fitting);
  }

  if (session.isValid()) {
    session.commit();
    LOG_DEBUG << "CALIB SAVE OK";
  } else {
    LOG_DEBUG << session.lastError().text();
    session.rollback();
  }

  m_removedPoints.clear();

  IPageWidget::save();
}

void CalibPageWgt::giveUp() {
  m_removedPoints.clear();
  m_segmentBreakpoints.clear();
  m_polyDegrees.clear();
  m_splineAuto.clear();
  IPageWidget::giveUp();
}

void CalibPageWgt::onSwitchFitting() {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow == -1 || sampTypeRow == -1) {
    this->setEnabled(false);
    return;
  }

  if (subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow >= ptr->m_sampTypePtrVect.size()) {
    this->setEnabled(false);
    return;
  }

  this->setEnabled(true);

  FittingPtr fitting = currentFittingPtr();
  bindPointsToFitting(fitting);
  displayFittingPointData(fitting);

  const int algoIdx = ui->cbbFittingAlgo->currentIndex();
  if (algoIdx >= 0 && algoIdx < m_algoOptions.size()) {
    refreshFittingResultForAlgo(m_algoOptions[algoIdx].algo);
  } else {
    displayFittingResult(FittingPtr());
  }
  updateSegmentControls();
}

void CalibPageWgt::on_cbbFittingAlgo_currentIndexChanged(int index) {
  if (index < 0 || index >= m_algoOptions.size())
    return;

  const auto &opt = m_algoOptions[index];
  refreshFittingResultForAlgo(opt.algo);
  updateFormulaPixmap(opt.iconName);
  updateSegmentControls();
}

void CalibPageWgt::initUi() {
  connect(ui->listSubItem, &QListWidget::currentRowChanged, this,
          &CalibPageWgt::onSwitchFitting);
  connect(ui->listSampType, &QListWidget::currentRowChanged, this,
          &CalibPageWgt::onSwitchFitting);
  ui->ledBiasR->setReadOnly(true);
  ui->ledBiasR->setPlaceholderText(QStringLiteral(""));
}

void CalibPageWgt::initModel() {
  m_calibModel = new QStandardItemModel(16, 2, this);
  // Recompute the fit status when the user changes any calibration input.
  connect(m_calibModel, &QAbstractItemModel::dataChanged, this,
          [this](const QModelIndex &, const QModelIndex &, const QVector<int> &) {
            updateSegmentControls();
          });
  m_calibModel->setHeaderData(0, Qt::Horizontal, tr("浓度"));
  m_calibModel->setHeaderData(1, Qt::Horizontal, tr("反应度"));
  ui->tableViewCalib->setModel(m_calibModel);
  ui->tableViewCalib->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  DoubleSpinBoxDelegate *delegate;
  ui->tableViewCalib->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewCalib->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);

  m_verifyModel = new QStandardItemModel(20, 2, this);
  m_verifyModel->setHeaderData(0, Qt::Horizontal, tr("反应度"));
  m_verifyModel->setHeaderData(1, Qt::Horizontal, tr("浓度"));

  ui->tableViewVerify->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewVerify->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewVerify->setModel(m_verifyModel);
  ui->tableViewVerify->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  on_btnClear_clicked();
  on_btnClearFP_clicked();

  m_solubilityModel = new QStandardItemModel(16, 4, this);
  m_solubilityModel->setHeaderData(0, Qt::Horizontal, tr("反应度"));
  m_solubilityModel->setHeaderData(1, Qt::Horizontal, tr("浓度"));
  m_solubilityModel->setHeaderData(2, Qt::Horizontal, tr("计算浓度"));
  m_solubilityModel->setHeaderData(3, Qt::Horizontal, tr("偏差%"));
  ui->tableViewSolubility->setModel(m_solubilityModel);
  ui->tableViewSolubility->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui->tableViewSolubility->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  ui->tableViewSolubility->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);
  ui->tableViewSolubility->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);
  ui->tableViewSolubility->setItemDelegateForColumn(
      2, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);

  m_reactivityModel = new QStandardItemModel(16, 4, this);
  m_reactivityModel->setHeaderData(0, Qt::Horizontal, tr("浓度"));
  m_reactivityModel->setHeaderData(1, Qt::Horizontal, tr("反应度"));
  m_reactivityModel->setHeaderData(2, Qt::Horizontal, tr("计算反应度"));
  m_reactivityModel->setHeaderData(3, Qt::Horizontal, tr("偏差%"));
  ui->tableViewReactivity->setModel(m_reactivityModel);
  ui->tableViewReactivity->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui->tableViewReactivity->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  ui->tableViewReactivity->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);
  ui->tableViewReactivity->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);
  ui->tableViewReactivity->setItemDelegateForColumn(
      2, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);

  // ui->sbxLineMin->setRange(0, 1000000);
  // ui->sbxLineMax->setRange(0, 1000000);
  connect(
      ui->sbxLineMin, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
      [this](double) { handleLineRangeEdit(true); }, Qt::UniqueConnection);
  connect(
      ui->sbxLineMax, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
      [this](double) { handleLineRangeEdit(false); }, Qt::UniqueConnection);
}

void CalibPageWgt::initAlgo(DeviceType dev) {
  ui->cbbFittingAlgo->blockSignals(true);
  ui->cbbFittingAlgo->clear();
  m_algoOptions.clear();

  const bool isFluor = (dev == DeviceType::DT_Fluor);
  for (const auto &meta : kAlgoMeta) {
    if (meta.requireFluor && !isFluor)
      continue;
    ui->cbbFittingAlgo->addItem(tr(meta.label));
    m_algoOptions.append(AlgoOption{meta.algo, QString::fromLatin1(meta.icon)});
  }
  ui->cbbFittingAlgo->blockSignals(false);

  if (!m_algoOptions.isEmpty()) {
    ui->cbbFittingAlgo->setCurrentIndex(0);
    on_cbbFittingAlgo_currentIndexChanged(0);
  }
}

void CalibPageWgt::displayFittingPointData(const FittingPtr &fitPtr) {
  const calibfit::FittingAlgo targetAlgo =
      fitPtr ? fitPtr->m_calibMethod : calibfit::FittingAlgo::Linear;
  const int algoIndex = findAlgoIndex(targetAlgo);
  if (algoIndex >= 0 && algoIndex < m_algoOptions.size()) {
    QSignalBlocker block(ui->cbbFittingAlgo);
    ui->cbbFittingAlgo->setCurrentIndex(algoIndex);
    updateFormulaPixmap(m_algoOptions[algoIndex].iconName);
  } else if (!m_algoOptions.isEmpty()) {
    QSignalBlocker block(ui->cbbFittingAlgo);
    ui->cbbFittingAlgo->setCurrentIndex(0);
    updateFormulaPixmap(m_algoOptions[0].iconName);
  }

  syncLineRangeControls(fitPtr);

  std::vector<double> xVect;
  std::vector<double> yVect;
  if (fitPtr) {
    fitPtr->getCalibData(xVect, yVect);
  }

  const int rowCount = m_calibModel->rowCount();
  const std::size_t limit = static_cast<std::size_t>(rowCount);
  const std::size_t pointCount = std::min({xVect.size(), yVect.size(), limit});
  for (int row = 0; row < rowCount; ++row) {
    if (static_cast<std::size_t>(row) < pointCount) {
      m_calibModel->setData(m_calibModel->index(row, 0), xVect[row]);
      m_calibModel->setData(m_calibModel->index(row, 1), yVect[row]);
    } else {
      m_calibModel->setData(m_calibModel->index(row, 0), QVariant());
      m_calibModel->setData(m_calibModel->index(row, 1), QVariant());
    }
  }
}

void CalibPageWgt::resetDeviationTables() {
  if (!m_solubilityModel || !m_reactivityModel)
    return;

  for (int row = 0; row < m_solubilityModel->rowCount(); ++row) {
    for (int col = 0; col < m_solubilityModel->columnCount(); ++col) {
      m_solubilityModel->setData(m_solubilityModel->index(row, col), 0);
    }
  }
  for (int row = 0; row < m_reactivityModel->rowCount(); ++row) {
    for (int col = 0; col < m_reactivityModel->columnCount(); ++col) {
      m_reactivityModel->setData(m_reactivityModel->index(row, col), 0);
    }
  }
}

void CalibPageWgt::displayFittingResult(const FittingPtr &fitPtr) {
  if (fitPtr.isNull() || fitPtr->m_calibPara.isEmpty()) {
    ui->textBrowser->clear();
    ui->ledBiasR->setText(QStringLiteral("N/A"));
    resetDeviationTables();
    ui->wgtGraphics->clearAll();
    return;
  }

  auto model = fitPtr->toCalibModel();
  if (!model) {
    ui->textBrowser->clear();
    ui->ledBiasR->setText(QStringLiteral("N/A"));
    resetDeviationTables();
    ui->wgtGraphics->clearAll();
    return;
  }

  std::vector<double> xVect;
  std::vector<double> yVect;
  fitPtr->getCalibData(xVect, yVect);
  if (!xVect.empty() && xVect.size() == yVect.size())
    model->setPoint(xVect, yVect);

  const std::string doc = model->toString();
  if (doc.empty()) {
    ui->textBrowser->clear();
  } else {
    ui->textBrowser->setPlainText(
        QString::fromUtf8(doc.c_str(), static_cast<int>(doc.size())));
  }

  double deviation = model->calculate_deviation_r();
  ui->ledBiasR->setText(std::isfinite(deviation)
                            ? QString::number(deviation, 'f', 6)
                            : QStringLiteral("N/A"));

  resetDeviationTables();

  const int rowCount =
      std::min(m_solubilityModel->rowCount(), m_reactivityModel->rowCount());
  for (int row = 0; row < rowCount; ++row) {
    if (static_cast<std::size_t>(row) >= xVect.size() ||
        static_cast<std::size_t>(row) >= yVect.size())
      break;

    const double x = xVect[static_cast<std::size_t>(row)];
    const double y = yVect[static_cast<std::size_t>(row)];
    if (qFuzzyIsNull(x) && qFuzzyIsNull(y))
      continue;

    const double cx = model->inverse(y);
    const double cy = model->forward(x);

    auto deviationPercent = [](double actual, double calc) -> QString {
      if (!std::isfinite(actual) || !std::isfinite(calc))
        return QStringLiteral("N/A");
      if (qFuzzyIsNull(actual) || qFuzzyIsNull(calc))
        return qFuzzyIsNull(actual) && qFuzzyIsNull(calc)
                   ? QStringLiteral("0%")
                   : QStringLiteral("N/A");
      const double higher = actual > calc ? actual : calc;
      const double lower = actual > calc ? calc : actual;
      if (qFuzzyIsNull(lower))
        return QStringLiteral("N/A");
      const double percent = (higher / lower) * 100.0 - 100.0;
      return QString::number(percent, 'f', 2) + '%';
    };

    const QString dxStr = deviationPercent(x, cx);
    const QString dyStr = deviationPercent(y, cy);

    m_solubilityModel->setData(m_solubilityModel->index(row, 0), y);
    m_solubilityModel->setData(m_solubilityModel->index(row, 1), x);
    m_solubilityModel->setData(m_solubilityModel->index(row, 2), cx);
    m_solubilityModel->setData(m_solubilityModel->index(row, 3), dxStr);

    m_reactivityModel->setData(m_reactivityModel->index(row, 0), x);
    m_reactivityModel->setData(m_reactivityModel->index(row, 1), y);
    m_reactivityModel->setData(m_reactivityModel->index(row, 2), cy);
    m_reactivityModel->setData(m_reactivityModel->index(row, 3), dyStr);
  }

  ui->wgtGraphics->setFitting(fitPtr);
}

void CalibPageWgt::refreshFittingResultForAlgo(calibfit::FittingAlgo algo) {
  FittingPtr fitting = currentFittingPtr();
  if (!fitting.isNull() && !fitting->m_calibPara.isEmpty() &&
      fitting->m_calibMethod == algo) {
    displayFittingResult(fitting);
  } else {
    displayFittingResult(FittingPtr());
  }
}

std::shared_ptr<calibfit::PcModelAdapter> CalibPageWgt::currentFitModel() {
  auto comboIdx = ui->cbbFittingAlgo->currentIndex();
  if (comboIdx < 0 || comboIdx >= m_algoOptions.size())
    return nullptr;

  FittingPtr fitting = currentFittingPtr();
  if (fitting.isNull())
    return nullptr;
  if (fitting->m_calibPara.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
    return nullptr;
  }

  auto model = fitting->toCalibModel();
  if (!model) {
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
    return nullptr;
  }
  // model->setDomain(fitting->m_lineMin, fitting->m_lineMax);
  return model;
}

FittingPtr CalibPageWgt::currentFittingPtr() const {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  if (ptr.isNull())
    return {};
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();

  // 验证索引有效性
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= ptr->m_sampTypePtrVect.size()) {
    // QMessageBox::warning(this, tr("错误"), tr("索引超出范围！"));
    return nullptr;
  }

  const QString key = makeIndexKey(subItemRow, sampTypeRow);
  auto &fittingMap = DataSrv::instance().fittingMap();
  auto it = fittingMap.find(key);
  if (it == fittingMap.end())
    return {};
  return it.value();
}

int CalibPageWgt::findAlgoIndex(calibfit::FittingAlgo algo) const {
  for (int i = 0; i < m_algoOptions.size(); ++i) {
    if (m_algoOptions[i].algo == algo)
      return i;
  }
  return -1;
}

void CalibPageWgt::syncCalibTableToFitting(FittingPtr fitPtr, QString fitKey) {
  if (fitPtr.isNull())
    return;

  std::vector<double> xs;
  std::vector<double> ys;
  const int rowCount = m_calibModel->rowCount();
  xs.reserve(static_cast<size_t>(rowCount));
  ys.reserve(static_cast<size_t>(rowCount));

  if (!readCalibrationPoints(m_calibModel,xs,ys)) {
    QMessageBox::warning(this,tr("校准数据"),
                         tr("校准点不完整或包含无效数值，无法保存。"));
    return;
  }

  const int newCount = static_cast<int>(std::min(xs.size(), ys.size()));
  auto &points = fitPtr->m_fittingPointVect;
  auto &recycle = m_removedPoints[fitKey];

  if (points.size() > newCount) {
    for (int idx = newCount; idx < points.size(); ++idx) {
      const auto &pt = points.at(idx);
      if (!pt.isNull())
        recycle.append(pt);
    }
  }

  points.resize(newCount);
  for (int idx = 0; idx < newCount; ++idx) {
    FittPointPtr &pt = points[idx];
    if (pt.isNull()) {
      if (!recycle.isEmpty()) {
        pt = recycle.takeLast();
      } else {
        pt = QSharedPointer<FittPointPo>::create();
        pt->m_id = -1;
      }
    }
    pt->m_solubility = xs[static_cast<size_t>(idx)];
    pt->m_reactivity = ys[static_cast<size_t>(idx)];
    pt->m_fittingPtr = fitPtr;
  }

  bindPointsToFitting(fitPtr);
}

void CalibPageWgt::on_btnClear_clicked() {
  for (int i = 0; i < m_verifyModel->rowCount(); i++) {
    for (int j = 0; j < m_verifyModel->columnCount(); j++) {
      m_verifyModel->setData(m_verifyModel->index(i, j), 0);
    }
  }
}

void CalibPageWgt::on_btnClearFP_clicked() {
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    for (int j = 0; j < m_calibModel->columnCount(); j++) {
      m_calibModel->setData(m_calibModel->index(i, j), QVariant());
    }
  }
}

void CalibPageWgt::on_btnFitting_clicked() {
  int comboIdx = ui->cbbFittingAlgo->currentIndex();
  if (comboIdx < 0 || comboIdx >= m_algoOptions.size())
    return;

  std::vector<double> xVect, yVect;
  xVect.reserve(m_calibModel->rowCount());
  yVect.reserve(m_calibModel->rowCount());
  if (!readCalibrationPoints(m_calibModel,xVect,yVect)) {
    QMessageBox::warning(this,tr("校准数据"),
                         tr("请完整填写每个校准点的浓度与反应度，且必须为有限数值。"));
    return;
  }

  // Fit all calibrators with selected interior breakpoints.
  auto algo = m_algoOptions[comboIdx].algo;
  const QString segmentKey = makeIndexKey(ui->listSubItem->currentRow(),
                                          ui->listSampType->currentRow())+
                             QStringLiteral(":")+QString::number(int(algo));
  const bool segmented=algo==calibfit::FittingAlgo::MultiLine ||
                       algo==calibfit::FittingAlgo::Poly ||
                       algo==calibfit::FittingAlgo::SplineCubic;
  const auto knots=segmented?currentSegmentBreakpoints(segmentKey,xVect)
                            :std::vector<double>{};
  if ((algo == calibfit::FittingAlgo::MultiLine ||
       (algo == calibfit::FittingAlgo::SplineCubic &&
        !currentSplineAutomatic(segmentKey))) && knots.empty()) {
    QMessageBox::warning(this, tr("分段设置"),
                         tr("至少需要 2 段及足够的校准点，请先配置分段。"));
    return;
  }
  auto model = std::make_shared<calibfit::PcModelAdapter>();
  model->setDomain(ui->sbxLineMin->value(), ui->sbxLineMax->value());
  const unsigned polyDegree =
      algo == calibfit::FittingAlgo::Poly ? currentPolynomialDegree(segmentKey) : 2;
  if (!model->fit(algo, xVect, yVect, knots, polyDegree)) {
    QMessageBox::warning(this, tr("提示"), tr("拟合失败！"));
    return;
  }

  // 获取项目
  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= ptr->m_sampTypePtrVect.size()) {
    QMessageBox::warning(this, tr("错误"), tr("索引超出范围！"));
    return;
  }

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
  const QString fitKey = makeIndexKey(subItemRow, sampTypeRow);

  auto &fittingMap = DataSrv::instance().fittingMap();
  FittingPtr fitting = currentFittingPtr();
  const bool needInsert = fitting.isNull();
  if (needInsert) {
    fitting.reset(new FittingPo);
    fitting->m_id = -1;
    fitting->m_subItemPtr = subItem;
    fitting->m_sampTypePtr = sampType;
    fitting->m_calibMethod = algo;
  }
  if (!fitting->fromCalibModel(*model)) {
    QMessageBox::warning(this, tr("提示"), tr("模型序列化失败！"));
    return;
  }
  if (needInsert) {
    fittingMap.insert(fitKey, fitting);
  }

  this->syncCalibTableToFitting(fitting, fitKey);
  this->displayFittingPointData(fitting);
  this->refreshFittingResultForAlgo(algo);
  updateSegmentControls();

  emit valueChange();
}

void CalibPageWgt::on_btnCalcX_clicked() {
  auto model = currentFitModel();
  if (!model)
    return;

  for (int i = 0; i < 20; i++) {
    auto y = m_verifyModel->data(m_verifyModel->index(i, 0)).toDouble();
    if (y == 0)
      break;

    auto x = model->inverse(y);
    m_verifyModel->setData(m_verifyModel->index(i, 1), x);
  }
}

void CalibPageWgt::on_btnCalcY_clicked() {
  auto model = currentFitModel();
  if (!model)
    return;

  for (int i = 0; i < 20; i++) {
    auto x = m_verifyModel->data(m_verifyModel->index(i, 1)).toDouble();
    if (x == 0)
      break;

    auto y = model->forward(x);
    m_verifyModel->setData(m_verifyModel->index(i, 0), y);
  }
}

void CalibPageWgt::on_btnAutoSort_clicked() {
  std::vector<std::pair<double, double>> xy;
  // 预分配内存以提高性能
  xy.reserve(m_calibModel->rowCount());

  std::vector<double> validX,validY;
  if (!readCalibrationPoints(m_calibModel,validX,validY)) {
    QMessageBox::warning(this,tr("校准数据"),
                         tr("校准点不完整或包含无效数值，无法排序。"));
    return;
  }
  for(size_t i=0;i<validX.size();++i)
    xy.emplace_back(validX[i],validY[i]);

  std::sort(xy.begin(), xy.end(),
            [](auto &a, auto &b) { return a.first < b.first; });

  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    if (i < xy.size()) {
      m_calibModel->setData(m_calibModel->index(i, 0), xy[i].first);
      m_calibModel->setData(m_calibModel->index(i, 1), xy[i].second);
    } else {
      m_calibModel->setData(m_calibModel->index(i, 0), QVariant());
      m_calibModel->setData(m_calibModel->index(i, 1), QVariant());
    }
  }
}

// 新增：公共方法实现
void CalibPageWgt::populateSubItemList(const ItemPtr &ptr, int defaultRow) {
  ui->listSubItem->blockSignals(true);
  ui->listSubItem->clear();
  for (auto siPtr : ptr->m_subItemPtrVect) {
    ui->listSubItem->addItem(siPtr->m_name);
  }
  ui->listSubItem->setCurrentRow(defaultRow);
  ui->listSubItem->blockSignals(false);
}

void CalibPageWgt::populateSampTypeList(const ItemPtr &ptr, int defaultRow) {
  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  for (const auto &stPtr : ptr->m_sampTypePtrVect) {
    ui->listSampType->addItem(EnumMappings::toText(stPtr->m_sampType));
  }
  ui->listSampType->setCurrentRow(defaultRow);
  ui->listSampType->blockSignals(false);
}

void CalibPageWgt::syncLineRangeControls(const FittingPtr &fitPtr) {
  QSignalBlocker blockMin(ui->sbxLineMin);
  QSignalBlocker blockMax(ui->sbxLineMax);
  const double minValue = fitPtr.isNull() ? kDefaultLineMin : fitPtr->m_lineMin;
  const double rawMax = fitPtr.isNull()
                            ? kDefaultLineMax
                            : static_cast<double>(fitPtr->m_lineMax);
  const double maxValue = std::max(minValue, rawMax);
  const double minRounded = static_cast<double>((minValue));
  const double maxRounded = static_cast<double>((maxValue));
  ui->sbxLineMin->setValue(minRounded);
  ui->sbxLineMax->setValue(maxRounded);
}

void CalibPageWgt::handleLineRangeEdit(bool fromMin) {
  if (m_lineRangeGuard)
    return;
  m_lineRangeGuard = true;
  auto minValue = ui->sbxLineMin->value();
  auto maxValue = ui->sbxLineMax->value();
  if (fromMin && minValue > maxValue) {
    ui->sbxLineMax->setValue(minValue);
    maxValue = minValue;
  } else if (!fromMin && maxValue < minValue) {
    ui->sbxLineMin->setValue(maxValue);
    minValue = maxValue;
  }
  m_lineRangeGuard = false;

  auto fitting = currentFittingPtr();
  if (fitting.isNull())
    return;
  fitting->m_lineMin = static_cast<float>(ui->sbxLineMin->value());
  fitting->m_lineMax = static_cast<float>(ui->sbxLineMax->value());
  ui->wgtGraphics->setFitting(fitting);
  emit valueChange();
}


QVector<double> CalibPageWgt::storedBreakpoints(const FittingPtr &fit) const {
  QVector<double> knots;
  if(!fit || fit->m_calibPara.isEmpty())return knots;
  const char *bytes=fit->m_calibPara.constData();
  const int size=fit->m_calibPara.size();
  switch(fit->m_calibMethod) {
  case calibfit::FittingAlgo::MultiLine: {
    fluor::ParamsMultiLine p;
    if(!p.ParseFromArray(bytes,size))return knots;
    for(int i=1;i<p.segs_size();++i)knots.push_back(p.segs(i).x0());
    break;
  }
  case calibfit::FittingAlgo::Poly: {
    fluor::ParamsPoly p;
    if(!p.ParseFromArray(bytes,size))return knots;
    for(int i=1;i<p.segs_size();++i)knots.push_back(p.segs(i).x0());
    break;
  }
  case calibfit::FittingAlgo::SplineCubic: {
    fluor::ParamsSplineCubic p;
    if(!p.ParseFromArray(bytes,size))return knots;
    for(int i=1;i<p.segs_size();++i)knots.push_back(p.segs(i).x0());
    break;
  }
  default: break;
  }
  return knots;
}

unsigned CalibPageWgt::storedPolynomialDegree(const FittingPtr &fit) const {
  if (!fit || fit->m_calibMethod!=calibfit::FittingAlgo::Poly ||
      fit->m_calibPara.isEmpty()) return 2;
  fluor::ParamsPoly p;
  if (!p.ParseFromArray(fit->m_calibPara.constData(),
                        fit->m_calibPara.size())) return 0;
  return p.degree()>=2 && p.degree()<=5 ? p.degree() : 0;
}

unsigned CalibPageWgt::currentPolynomialDegree(const QString &key) const {
  const auto found=m_polyDegrees.constFind(key);
  if (found!=m_polyDegrees.cend()) return found.value();
  const unsigned saved=storedPolynomialDegree(currentFittingPtr());
  return saved ? saved : 2;
}

bool CalibPageWgt::storedSplineAutomatic(const FittingPtr &fit) const {
  if (!fit || fit->m_calibMethod != calibfit::FittingAlgo::SplineCubic ||
      fit->m_calibPara.isEmpty()) return false;
  fluor::ParamsSplineCubic params;
  return params.ParseFromArray(fit->m_calibPara.constData(),
                               fit->m_calibPara.size()) &&
         params.automatic_knots();
}

bool CalibPageWgt::currentSplineAutomatic(const QString &key) const {
  const auto pending=m_splineAuto.constFind(key);
  if (pending != m_splineAuto.cend()) return pending.value();
  return storedSplineAutomatic(currentFittingPtr());
}

std::vector<double> CalibPageWgt::currentSegmentBreakpoints(
    const QString &fitKey,const std::vector<double> &x) const {
  const auto found=m_segmentBreakpoints.constFind(fitKey);
  const auto fitted=currentFittingPtr();
  const int index=ui->cbbFittingAlgo->currentIndex();
  const auto algo=m_algoOptions[index].algo;
  const bool saved=fitted && fitted->m_calibMethod==algo &&
                   !fitted->m_calibPara.isEmpty();
  if (algo==calibfit::FittingAlgo::SplineCubic &&
      currentSplineAutomatic(fitKey))
    return {}; // Empty cuts select automatic knots in SplineCubicModel.
  QVector<double> knots=found!=m_segmentBreakpoints.cend()
                           ?found.value():saved?storedBreakpoints(fitted):QVector<double>{};
  if ((algo==calibfit::FittingAlgo::MultiLine ||
       algo==calibfit::FittingAlgo::SplineCubic) &&
      found==m_segmentBreakpoints.cend() && !saved &&
      x.size()>=(algo==calibfit::FittingAlgo::SplineCubic ? 4u : 3u)) {
    std::vector<double> sorted=x;
    std::sort(sorted.begin(),sorted.end());
    knots.push_back(sorted[sorted.size()/2]);
  }
  return std::vector<double>(knots.cbegin(),knots.cend());
}

bool CalibPageWgt::matchesFittedCalibrators(const FittingPtr &fit) const {
  if (!fit) return false;
  std::vector<double> fittedX, fittedY;
  fit->getCalibData(fittedX, fittedY);
  if (fittedX.size() != fittedY.size()) return false;

  std::vector<double> actualX,actualY;
  if (!readCalibrationPoints(m_calibModel,actualX,actualY)) return false;
  return actualX==fittedX && actualY==fittedY;
}

void CalibPageWgt::updateSegmentControls() {
  const int index=ui->cbbFittingAlgo->currentIndex();
  const bool valid=index>=0 && index<m_algoOptions.size();
  const auto algo=valid ? m_algoOptions[index].algo : calibfit::FittingAlgo::Linear;
  const bool segmented=algo==calibfit::FittingAlgo::SplineCubic ||
                       algo==calibfit::FittingAlgo::MultiLine ||
                       algo==calibfit::FittingAlgo::Poly;
  ui->wgtSegmentConfig->setVisible(segmented);
  if (!segmented) return;

  const bool spline=algo==calibfit::FittingAlgo::SplineCubic;
  const bool poly=algo==calibfit::FittingAlgo::Poly;
  ui->btnSegmentConfig->setVisible(true);
  const QString key=makeIndexKey(ui->listSubItem->currentRow(),
                                 ui->listSampType->currentRow())+
                    QStringLiteral(":")+QString::number(int(algo));
  const auto pending=m_segmentBreakpoints.constFind(key);
  const bool hasPending=pending!=m_segmentBreakpoints.cend();
  const auto fit=currentFittingPtr();
  const bool fitted=fit && fit->m_calibMethod==algo &&
                    !fit->m_calibPara.isEmpty();
  const QVector<double> fittedKnots=fitted ? storedBreakpoints(fit) : QVector<double>{};
  const bool automatic=spline && currentSplineAutomatic(key);
  const QVector<double> knots=hasPending ? pending.value() : fittedKnots;

  bool sameKnots=automatic ? true : knots.size()==fittedKnots.size();
  for (int i=0;!automatic && sameKnots && i<knots.size();++i)
    sameKnots=std::abs(knots[i]-fittedKnots[i])<=
        1e-5*std::max({1.0,std::abs(knots[i]),std::abs(fittedKnots[i])});
  const bool sameDegree=!poly ||
      (storedPolynomialDegree(fit)>=2 &&
       currentPolynomialDegree(key)==storedPolynomialDegree(fit));
  const bool sameSplineMode=!spline ||
      automatic==storedSplineAutomatic(fit);
  const bool match=fitted && sameKnots && sameDegree && sameSplineMode &&
                   matchesFittedCalibrators(fit);
  const auto status=calibfit::resolveSegmentFitStatus(hasPending||fitted,match);
  const int count=automatic && fitted ? fittedKnots.size()+1 : knots.size()+1;
  if (spline && automatic) {
    switch (status) {
    case calibfit::SegmentFitStatus::Unconfigured:
      ui->lblSegmentSummary->setText(tr("未配置")); break;
    case calibfit::SegmentFitStatus::Configured:
      ui->lblSegmentSummary->setText(tr("已配置 · 自动节点")); break;
    case calibfit::SegmentFitStatus::Fitted:
      ui->lblSegmentSummary->setText(
          tr("已拟合 · %1 段（自动节点）").arg(count)); break;
    }
    return;
  }
  switch (status) {
  case calibfit::SegmentFitStatus::Unconfigured:
    ui->lblSegmentSummary->setText(tr("未配置"));
    break;
  case calibfit::SegmentFitStatus::Configured:
    ui->lblSegmentSummary->setText(poly
        ? tr("已配置 · %1 段 · %2 次").arg(count).arg(int(currentPolynomialDegree(key)))
        : tr("已配置 · %1 段").arg(count));
    break;
  case calibfit::SegmentFitStatus::Fitted:
    ui->lblSegmentSummary->setText(poly
        ? tr("已拟合 · %1 段 · %2 次").arg(count).arg(int(currentPolynomialDegree(key)))
        : tr("已拟合 · %1 段").arg(count));
    break;
  }
}

void CalibPageWgt::on_btnSegmentConfig_clicked() {
  const int index=ui->cbbFittingAlgo->currentIndex();
  if(index<0||index>=m_algoOptions.size())return;
  const auto algo=m_algoOptions[index].algo;
  if(algo!=calibfit::FittingAlgo::MultiLine &&
     algo!=calibfit::FittingAlgo::Poly &&
     algo!=calibfit::FittingAlgo::SplineCubic)return;

  std::vector<double> x,y;
  if (!readCalibrationPoints(m_calibModel,x,y)) {
    QMessageBox::warning(this,tr("分段设置"),
                         tr("请完整填写校准点，且使用有限数值。"));
    return;
  }
  const size_t required=algo==calibfit::FittingAlgo::SplineCubic ? 4u : 3u;
  if(x.size()<required||x.size()>calibfit::Limits::max_points) {
    QMessageBox::warning(this,tr("分段设置"),
                         tr("请至少输入 %1 个有效校准点（最多 16 个）。").arg(int(required)));
    return;
  }
  std::vector<double> sorted=x;
  std::sort(sorted.begin(),sorted.end());
  if(std::adjacent_find(sorted.begin(),sorted.end())!=sorted.end()) {
    QMessageBox::warning(this,tr("分段设置"),tr("校准浓度不能重复。"));
    return;
  }
  const QString key=makeIndexKey(ui->listSubItem->currentRow(),
                                ui->listSampType->currentRow())+
                    QStringLiteral(":")+QString::number(int(algo));
  const auto knots=currentSegmentBreakpoints(key,x);
  const auto fitted=currentFittingPtr();
  const bool configured=m_segmentBreakpoints.contains(key)||
        (fitted&&fitted->m_calibMethod==algo&&!fitted->m_calibPara.isEmpty());
  SegmentConfigDlg dialog(algo,x,y,knots,configured,m_themeMode,this,
                          algo==calibfit::FittingAlgo::Poly
                              ? currentPolynomialDegree(key) : 2,
                          algo==calibfit::FittingAlgo::SplineCubic &&
                              currentSplineAutomatic(key));
  if(dialog.exec()!=QDialog::Accepted)return;
  QVector<double> selected;
  for(double knot:dialog.breakpoints())selected.push_back(knot);
  m_segmentBreakpoints[key]=selected;
  if (algo==calibfit::FittingAlgo::Poly)
    m_polyDegrees[key]=dialog.degree();
  if (algo==calibfit::FittingAlgo::SplineCubic)
    m_splineAuto[key]=dialog.automaticSpline();
  updateSegmentControls(); // Keep configured state if fitting is rejected.
  on_btnFitting_clicked();
}
