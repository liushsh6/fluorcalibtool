#include "CalibPageWgt.h"

#include <QBuffer>
#include <QInputDialog>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QPushButton>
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
#include "database/po/CalibrationBindingPo.h"
#include "database/po/RangeProfilePo.h"
#include "widgets/dialog/CalibrationConfigDlg.hpp"
#include "widgets/dialog/SegmentConfigDlg.h"
#include "widgets/page/SegmentFitStatus.h"
#include "database/po/PoCleanup.h"
#include "database/show/PoEnumMappings.h"
#include "database/calibfit/iface/PcModelAdapter.hpp"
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

void refreshProfileCache(const ItemPtr &item) {
  if (!item) return;
  auto &cache = DataSrv::instance().fittingMap();
  cache.clear();
  for (int i = 0; i < item->m_fittingPtrVect.size(); ++i)
    if (item->m_fittingPtrVect[i])
      cache.insert(QString::number(i), item->m_fittingPtrVect[i]);
}
void ensureFittingCache(const ItemPtr &item) {
  if (!item) return;
  if (item->m_fittingPtrVect.isEmpty())
    item->m_fittingPtrVect = DataSrv::fetchCalibrations(item);
  refreshProfileCache(item);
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
  m_segmentConfigs.clear();
  auto &srv = DataSrv::instance();
  // 1.初始化界面选择
  ItemPtr ptr = srv.itemPtr();
  this->initAlgo(ptr->m_deviceType);
  ensureFittingCache(ptr);

  this->populateProfileList(ptr, 0);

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
  m_segmentConfigs.clear();
  auto &srv = DataSrv::instance();
  ItemPtr ptr = srv.itemPtr();
  this->initAlgo(ptr->m_deviceType);
  ensureFittingCache(ptr);
  int profileIndex = 0;
  if (stRow >= 0 && stRow < ptr->m_subItemPtrVect.size() &&
      siRow >= 0 && siRow < ptr->m_sampTypePtrVect.size()) {
    const auto sub = ptr->m_subItemPtrVect[stRow];
    const auto sample = ptr->m_sampTypePtrVect[siRow];
    for (const auto &binding : ptr->m_bindingPtrVect) {
      if (!binding || binding->m_subItemPtr != sub ||
          binding->m_sampTypePtr != sample) continue;
      const int selected = ptr->m_fittingPtrVect.indexOf(binding->m_fittingPtr);
      if (selected >= 0) profileIndex = selected;
      break;
    }
  }
  this->populateProfileList(ptr, profileIndex);

  // Importing measured reactions does not invalidate shared coefficients.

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
    fittingMap.clear();
    m_segmentConfigs.clear();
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
    this->save();
    if (isChangeData()) return false; // Failed transaction: remain in editor.
  } else if (msgBox.clickedButton() == btnExit) {
    this->giveUp(); // 退出而不保存
  } else if (msgBox.clickedButton() == btnEdit) {
    return false; // 不退出
  }

  fittingMap.clear();
  m_segmentConfigs.clear();

  return true;
}

void CalibPageWgt::save() {
  const ItemPtr item = DataSrv::instance().itemPtr();
  if (!item) return;

  qx::QxSession session;
  FittPointPtrVect delPoints;
  for (auto it = m_removedPoints.cbegin(); it != m_removedPoints.cend(); ++it) {
    for (const auto &point : it.value()) {
      if (point && point->m_id > 0)
        delPoints.append(point);
    }
  }
  if (!delPoints.isEmpty())
    session += qx::dao::destroy_by_id(delPoints);

  CalibrationBindingPtrVect removedBindings;
  for (const auto &binding : m_deletedBindings)
    if (binding && binding->m_id > 0) removedBindings.append(binding);
  if (session.isValid() && !removedBindings.isEmpty())
    session += qx::dao::destroy_by_id(removedBindings);

  RangePtrVect removedRanges;
  for (const auto &range : m_deletedRanges)
    if (range && range->m_id > 0) removedRanges.append(range);
  if (session.isValid() && !removedRanges.isEmpty())
    session += qx::dao::destroy_by_id(removedRanges);

  RangeProfilePtrVect removedProfiles;
  for (const auto &profile : m_deletedRangeProfiles)
    if (profile && profile->m_id > 0) removedProfiles.append(profile);
  if (session.isValid() && !removedProfiles.isEmpty())
    session += qx::dao::destroy_by_id(removedProfiles);

  FittingPtrVect deleted;
  for (const auto &fit : m_deletedFittings)
    if (fit && fit->m_id > 0)
      deleted.append(fit);
  if (session.isValid() && !deleted.isEmpty())
    session += qx::dao::destroy_by_id(deleted);

  for (const auto &fit : item->m_fittingPtrVect) {
    if (!fit) continue;
    fit->m_itemPtr = item;
    bindPointsToFitting(fit);
  }
  for (const auto &profile : item->m_rangeProfilePtrVect) {
    if (!profile) continue;
    profile->m_itemPtr = item;
    for (const auto &range : profile->m_rangePtrVect)
      if (range) range->m_rangeProfilePtr = profile;
  }

  // Persist the complete graph, including newly created profile ids and points.
  if (session.isValid()) {
    session += qx::dao::save_with_relation_recursive(
        item, qx::dao::save_mode::e_check_insert_or_update, session.database());
  }
  if (!session.isValid() || !session.commit()) {
    const QString reason = session.lastError().text();
    session.rollback();
    LOG_WARN << "Calibration transaction failed:" << reason;
    QMessageBox::warning(this, tr("保存失败"),
                         tr("拟合曲线与参考范围保存失败：%1").arg(reason));
    return;
  }

  m_removedPoints.clear();
  m_deletedFittings.clear();
  m_deletedRangeProfiles.clear();
  m_deletedRanges.clear();
  m_deletedBindings.clear();
  IPageWidget::save();
}

void CalibPageWgt::giveUp() {
  m_removedPoints.clear();
  m_segmentConfigs.clear();
  m_deletedFittings.clear();
  m_deletedRangeProfiles.clear();
  m_deletedRanges.clear();
  m_deletedBindings.clear();
  DataSrv::instance().resetItemPtr();
  IPageWidget::giveUp();
}

void CalibPageWgt::onSwitchFitting() {
  const auto fitting = currentFittingPtr();
  ui->groupBox_2->setEnabled(bool(fitting));
  if (!fitting) {
    displayFittingPointData({});
    displayFittingResult({});
    return;
  }
  bindPointsToFitting(fitting);
  displayFittingPointData(fitting);
  const int algoIdx = ui->cbbFittingAlgo->currentIndex();
  if (algoIdx >= 0 && algoIdx < m_algoOptions.size())
    refreshFittingResultForAlgo(m_algoOptions[algoIdx].algo);
  else displayFittingResult({});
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
  ui->listSampType->hide();
  ui->label_3->hide();
  ui->label_2->setText(tr("拟合曲线库"));
  auto *actions = new QHBoxLayout;
  auto *add = new QPushButton(tr("新增"), this);
  auto *rename = new QPushButton(tr("重命名"), this);
  auto *remove = new QPushButton(tr("删除"), this);
  actions->addWidget(add);
  actions->addWidget(rename);
  actions->addWidget(remove);
  ui->gridLayout->addLayout(actions, 4, 0);
  auto *configuration = new QPushButton(tr("参考范围与绑定..."), this);
  configuration->setObjectName(QStringLiteral("btnCalibrationConfig"));
  ui->gridLayout->addWidget(configuration, 5, 0);
  connect(configuration, &QPushButton::clicked, this,
          &CalibPageWgt::on_btnCalibrationConfig_clicked);
  connect(add, &QPushButton::clicked, this, &CalibPageWgt::on_btnNewFitting_clicked);
  connect(rename, &QPushButton::clicked, this, &CalibPageWgt::on_btnRenameFitting_clicked);
  connect(remove, &QPushButton::clicked, this, &CalibPageWgt::on_btnRemoveFitting_clicked);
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
  const ItemPtr item = DataSrv::instance().itemPtr();
  const int row = ui->listSubItem->currentRow();
  if (!item || row < 0 || row >= item->m_fittingPtrVect.size())
    return {};
  return item->m_fittingPtrVect.at(row);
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
  const QString segmentKey = QString::number(ui->listSubItem->currentRow())+
                             QStringLiteral(":")+QString::number(int(algo));
  const bool segmented=algo==calibfit::FittingAlgo::MultiLine ||
                       algo==calibfit::FittingAlgo::Poly ||
                       algo==calibfit::FittingAlgo::SplineCubic;
  const auto knots=segmented?currentSegmentBreakpoints(segmentKey,xVect)
                            :std::vector<double>{};
  if ((algo == calibfit::FittingAlgo::MultiLine ||
       algo == calibfit::FittingAlgo::SplineCubic) && knots.empty()) {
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

  FittingPtr fitting = currentFittingPtr();
  if (!fitting) {
    QMessageBox::warning(this, tr("提示"), tr("请先创建一条拟合曲线。"));
    return;
  }
  const QString fitKey = QString::number(ui->listSubItem->currentRow());
  if (!fitting->fromCalibModel(*model)) {
    QMessageBox::warning(this, tr("提示"), tr("模型序列化失败！"));
    return;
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
void CalibPageWgt::populateProfileList(const ItemPtr &item, int selected) {
  QSignalBlocker blocker(ui->listSubItem);
  ui->listSubItem->clear();
  if (!item) return;
  for (int i = 0; i < item->m_fittingPtrVect.size(); ++i) {
    const auto fit = item->m_fittingPtrVect.at(i);
    ui->listSubItem->addItem(fit && !fit->m_name.isEmpty()
                            ? fit->m_name : tr("曲线 %1").arg(i + 1));
  }
  if (!item->m_fittingPtrVect.isEmpty())
    ui->listSubItem->setCurrentRow(qBound(0, selected, item->m_fittingPtrVect.size() - 1));
}

void CalibPageWgt::on_btnCalibrationConfig_clicked() {
  const auto item = DataSrv::instance().itemPtr();
  if (!item) return;
  if (calibration_ui::editConfiguration(
          item, m_deletedBindings, m_deletedRangeProfiles,
          m_deletedRanges, this))
    emit valueChange();
}

void CalibPageWgt::on_btnNewFitting_clicked() {
  const auto item = DataSrv::instance().itemPtr();
  if (!item) return;
  bool ok = false;
  const QString name = QInputDialog::getText(this, tr("新增曲线"),
      tr("曲线名称"), QLineEdit::Normal,
      tr("曲线 %1").arg(item->m_fittingPtrVect.size() + 1), &ok).trimmed();
  if (!ok || name.isEmpty()) return;
  for (const auto &existing : item->m_fittingPtrVect)
    if (existing && existing->m_name == name) {
      QMessageBox::warning(this, tr("提示"), tr("曲线名称不能重复。"));
      return;
    }
  FittingPtr fit = QSharedPointer<FittingPo>::create();
  fit->m_id = -1;
  fit->m_name = name;
  fit->m_itemPtr = item;
  fit->m_calibMethod = calibfit::FittingAlgo::Linear;
  item->m_fittingPtrVect.append(fit);
  refreshProfileCache(item);
  populateProfileList(item, item->m_fittingPtrVect.size() - 1);
  onSwitchFitting();
  emit valueChange();
}

void CalibPageWgt::on_btnRenameFitting_clicked() {
  const auto item = DataSrv::instance().itemPtr();
  const auto fit = currentFittingPtr();
  if (!item || !fit) return;
  bool ok = false;
  const QString name = QInputDialog::getText(this, tr("重命名曲线"),
      tr("曲线名称"), QLineEdit::Normal, fit->m_name, &ok).trimmed();
  if (!ok || name.isEmpty()) return;
  for (const auto &other : item->m_fittingPtrVect)
    if (other && other != fit && other->m_name == name) {
      QMessageBox::warning(this, tr("提示"), tr("曲线名称不能重复。"));
      return;
    }
  fit->m_name = name;
  populateProfileList(item, item->m_fittingPtrVect.indexOf(fit));
  emit valueChange();
}

void CalibPageWgt::on_btnRemoveFitting_clicked() {
  const auto item = DataSrv::instance().itemPtr();
  const auto fit = currentFittingPtr();
  if (!item || !fit) return;
  for (const auto &binding : item->m_bindingPtrVect)
    if (binding && (binding->m_fittingPtr == fit ||
        (fit->m_id > 0 && binding->m_fittingPtr &&
         binding->m_fittingPtr->m_id == fit->m_id))) {
      QMessageBox::warning(this, tr("提示"),
          tr("该曲线已被项目和样本类型引用，请先解除绑定。"));
      return;
    }
  const int row = ui->listSubItem->currentRow();
  if (fit->m_id > 0) m_deletedFittings.append(fit);
  item->m_fittingPtrVect.removeAt(row);
  m_removedPoints.clear();
  m_segmentConfigs.clear();
  refreshProfileCache(item);
  populateProfileList(item, qMin(row, item->m_fittingPtrVect.size() - 1));
  onSwitchFitting();
  emit valueChange();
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
  const auto model=fit ? fit->toCalibModel() : nullptr;
  if(!model)return knots;
  for(double knot:model->breakpoints())knots.push_back(knot);
  return knots;
}

unsigned CalibPageWgt::storedPolynomialDegree(const FittingPtr &fit) const {
  if (!fit || fit->m_calibMethod!=calibfit::FittingAlgo::Poly ||
      fit->m_calibPara.isEmpty()) return 2;
  const auto model=fit->toCalibModel();
  return model ? model->polynomialDegree() : 0;
}

unsigned CalibPageWgt::currentPolynomialDegree(const QString &key) const {
  const auto found=m_segmentConfigs.constFind(key);
  if (found!=m_segmentConfigs.cend()) return found.value().degree;
  const unsigned saved=storedPolynomialDegree(currentFittingPtr());
  return saved ? saved : 2;
}

std::vector<double> CalibPageWgt::currentSegmentBreakpoints(
    const QString &fitKey,const std::vector<double> &x) const {
  const auto found=m_segmentConfigs.constFind(fitKey);
  const auto fitted=currentFittingPtr();
  const int index=ui->cbbFittingAlgo->currentIndex();
  const auto algo=m_algoOptions[index].algo;
  const bool saved=fitted && fitted->m_calibMethod==algo &&
                   !fitted->m_calibPara.isEmpty();
  QVector<double> knots=found!=m_segmentConfigs.cend()
                           ?found.value().breakpoints
                           :saved?storedBreakpoints(fitted):QVector<double>{};
  if ((algo==calibfit::FittingAlgo::MultiLine ||
       algo==calibfit::FittingAlgo::SplineCubic) &&
      found==m_segmentConfigs.cend() && !saved &&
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

  const bool poly=algo==calibfit::FittingAlgo::Poly;
  ui->btnSegmentConfig->setVisible(true);
  const QString key=QString::number(ui->listSubItem->currentRow())+
                    QStringLiteral(":")+QString::number(int(algo));
  const auto pending=m_segmentConfigs.constFind(key);
  const bool hasPending=pending!=m_segmentConfigs.cend();
  const auto fit=currentFittingPtr();
  const bool fitted=fit && fit->m_calibMethod==algo &&
                    !fit->m_calibPara.isEmpty();
  const QVector<double> fittedKnots=fitted ? storedBreakpoints(fit) : QVector<double>{};
  const QVector<double> knots=hasPending ? pending.value().breakpoints : fittedKnots;

  bool sameKnots=knots.size()==fittedKnots.size();
  for (int i=0;sameKnots && i<knots.size();++i)
    sameKnots=std::abs(knots[i]-fittedKnots[i])<=
        1e-5*std::max({1.0,std::abs(knots[i]),std::abs(fittedKnots[i])});
  const bool sameDegree=!poly ||
      (storedPolynomialDegree(fit)>=2 &&
       currentPolynomialDegree(key)==storedPolynomialDegree(fit));
  const bool match=fitted && sameKnots && sameDegree &&
                   matchesFittedCalibrators(fit);
  const auto status=calibfit::resolveSegmentFitStatus(hasPending||fitted,match);
  const int count=knots.size()+1;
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
  const QString key=QString::number(ui->listSubItem->currentRow())+
                    QStringLiteral(":")+QString::number(int(algo));
  const auto knots=currentSegmentBreakpoints(key,x);
  const auto fitted=currentFittingPtr();
  const bool configured=m_segmentConfigs.contains(key)||
        (fitted&&fitted->m_calibMethod==algo&&!fitted->m_calibPara.isEmpty());
  SegmentConfigDlg dialog(algo,x,y,knots,configured,m_themeMode,this,
                          algo==calibfit::FittingAlgo::Poly
                              ? currentPolynomialDegree(key) : 2);
  if(dialog.exec()!=QDialog::Accepted)return;
  QVector<double> selected;
  for(double knot:dialog.breakpoints())selected.push_back(knot);
  m_segmentConfigs[key] = SegmentFitConfig{selected, dialog.degree()};
  updateSegmentControls(); // Keep configured state if fitting is rejected.
  on_btnFitting_clicked();
}
