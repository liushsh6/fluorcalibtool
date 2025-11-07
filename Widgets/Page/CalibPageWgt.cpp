#include "CalibPageWgt.h"

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QColor>
#include <QDataStream>
#include <QImage>
#include <QKeySequence>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QPalette>
#include <QShortcut>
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

#include "Database/Po/FittPointPo.h"
#include "Database/Po/PoCleanup.h"
#include "Database/calibfit/iface/ModelAdapters.hpp"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "ui_CalibPageWgt.h"

namespace {
struct AlgoMeta {
  const char *label;
  const char *icon;
  calibfit::FittingAlgo algo;
  bool requireFluor;
};

static const AlgoMeta kAlgoMeta[] = {
    {QT_TR_NOOP("1.直线拟合"), "1.line.svg", calibfit::FittingAlgo::Linear,
     false},
    {QT_TR_NOOP("2.对数拟合"), "11.logarithm.svg", calibfit::FittingAlgo::Log,
     true},
    {QT_TR_NOOP("3.指数拟合"), "13.exponentail.svg", calibfit::FittingAlgo::Exp,
     true},
    {QT_TR_NOOP("4.幂函数拟合"), "12.power.svg", calibfit::FittingAlgo::Power,
     true},
    {QT_TR_NOOP("5.希尔曲线拟合"), "14.hill.svg", calibfit::FittingAlgo::Hill,
     true},
    {QT_TR_NOOP("6.逻辑斯蒂3参数"), "9.logistic.svg",
     calibfit::FittingAlgo::Logist3P, true},
    {QT_TR_NOOP("7.逻辑斯蒂4参数"), "4.log4p.svg",
     calibfit::FittingAlgo::Logist4P, false},
    {QT_TR_NOOP("8.逻辑斯蒂5参数"), "5.log5p.svg",
     calibfit::FittingAlgo::Logist5P, false},
    {QT_TR_NOOP("9.指数5参数"), "6.exp5p.svg", calibfit::FittingAlgo::Exp5P,
     false},
    {QT_TR_NOOP("10.四参数增长模型"), "10.MMFModel.svg",
     calibfit::FittingAlgo::MMF, true},
    {QT_TR_NOOP("11.多项式"), "2.poly.svg", calibfit::FittingAlgo::Poly, false},
    {QT_TR_NOOP("12.分段线性"), "7.multiline.svg",
     calibfit::FittingAlgo::MultiLine, false},
    {QT_TR_NOOP("13.三次样条"), "3.spline.svg",
     calibfit::FittingAlgo::SplineCubic, false},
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

  const auto &sampTypes = item->sampTypePtrs();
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

QString selectionToPlainText(QTableView *view) {
  if (!view)
    return QString();
  QItemSelectionModel *selection = view->selectionModel();
  if (!selection || !selection->hasSelection())
    return QString();

  QModelIndexList indexes = selection->selectedIndexes();
  if (indexes.isEmpty())
    return QString();

  std::sort(indexes.begin(), indexes.end(),
            [](const QModelIndex &lhs, const QModelIndex &rhs) {
              if (lhs.row() == rhs.row())
                return lhs.column() < rhs.column();
              return lhs.row() < rhs.row();
            });

  QMap<int, QMap<int, QString>> rowData;
  for (QModelIndexList::const_iterator it = indexes.constBegin();
       it != indexes.constEnd(); ++it) {
    const QModelIndex &idx = *it;
    rowData[idx.row()].insert(idx.column(),
                              idx.data(Qt::DisplayRole).toString());
  }

  QStringList rows;
  for (QMap<int, QMap<int, QString>>::const_iterator it = rowData.constBegin();
       it != rowData.constEnd(); ++it) {
    const QMap<int, QString> &cols = it.value();
    if (cols.isEmpty())
      continue;
    QStringList pieces;
    int lastColumn = cols.firstKey() - 1;
    for (QMap<int, QString>::const_iterator colIt = cols.constBegin();
         colIt != cols.constEnd(); ++colIt) {
      const int colIndex = colIt.key();
      while (lastColumn + 1 < colIndex) {
        pieces.append(QString());
        ++lastColumn;
      }
      pieces.append(colIt.value());
      lastColumn = colIndex;
    }
    rows.append(pieces.join(QChar('\t')));
  }

  return rows.join(QChar('\n'));
}

void installCopyShortcut(QTableView *view) {
  if (!view)
    return;
  view->setSelectionMode(QAbstractItemView::ExtendedSelection);
  view->setSelectionBehavior(QAbstractItemView::SelectItems);

  QShortcut *copyShortcut = new QShortcut(QKeySequence::Copy, view);
  copyShortcut->setContext(Qt::WidgetWithChildrenShortcut);
  auto copyHandler = [view]() {
    const QString text = selectionToPlainText(view);
    if (!text.isEmpty())
      QApplication::clipboard()->setText(text);
  };
  QObject::connect(copyShortcut, &QShortcut::activated, view, copyHandler);
  QObject::connect(copyShortcut, &QShortcut::activatedAmbiguously, view,
                   copyHandler);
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
  if (ui && ui->wgtGraphics)
    ui->wgtGraphics->applyTheme(theme);
  updateParameterPalette();
  updateFormulaPixmap();
  setParameterText(m_currentParameterText);
}

void CalibPageWgt::updateFormulaPixmap() {
  if (!ui)
    return;
  if (m_currentFormulaIcon.isEmpty()) {
    ui->lblFunc->clear();
    return;
  }
  const QPixmap pixmap = themedFormulaPixmap(m_currentFormulaIcon, m_themeMode);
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

void CalibPageWgt::setParameterText(const QString &text) {
  if (!ui || !ui->textBrowser)
    return;

  m_currentParameterText = text;
  if (text.trimmed().isEmpty()) {
    ui->textBrowser->clear();
  } else {
    ui->textBrowser->setPlainText(text);
  }
  updateParameterPalette();
}

void CalibPageWgt::onEnter(EPageModel) {
  m_removedPoints.clear();
  auto &srv = DataSrv::instance();
  // 1.初始化界面选择
  ItemPtr ptr = srv.itemPtr();
  this->initAlgo(ptr->m_deviceType);
  ensureFittingCache(ptr);
  auto &fittingMap = srv.fittingMap();

  this->populateSubItemList(ptr, 0);
  this->populateSampTypeList(ptr, 0);

  this->onSwitchFitting();
}

void CalibPageWgt::onEnter(EPageModel epm, QVariant var) {
  Q_UNUSED(epm)
  // this->onEnter(e);
  // return;

  QVariantList varList = var.toList();
  if (varList.size() < 2) {
    QMessageBox::warning(this, tr("错误"), tr("数据格式错误！"));
    return;
  }
  int siRow = varList.takeLast().toInt();
  int stRow = varList.takeLast().toInt();

  // 选中实验中选中的项目和样本
  m_removedPoints.clear();
  auto &srv = DataSrv::instance();
  ItemPtr ptr = srv.itemPtr();
  this->initAlgo(ptr->m_deviceType);
  ensureFittingCache(ptr);
  auto &fittingMap = srv.fittingMap();

  this->populateSubItemList(ptr, stRow);
  this->populateSampTypeList(ptr, siRow);

  // 更新表格数据
  auto fitIdx = fittingIndex();
  if (fittingMap.contains(fitIdx)) {
    fittingMap[fitIdx]->m_calibPara.clear();
    fittingMap[fitIdx]->m_fittingPointVect.clear();
  }
  this->onSwitchFitting();

  LOG_INFO << "fitting data:" << varList;
  LOG_INFO << "siRow,stRow:" << siRow << stRow;

  for (int i = 0; i < varList.size(); i++) {
    m_calibModel->setData(m_calibModel->index(i, 1), varList[i]);
  }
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
  IPageWidget::giveUp();
}

void CalibPageWgt::onSwitchFitting() {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  auto &fittingMap = DataSrv::instance().fittingMap();

  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow == -1 || sampTypeRow == -1) {
    QMessageBox::critical(this, tr("错误"),
                          "数据库错误！无样本数据或子项目数据");
    this->setEnabled(false);
    return;
  }

  // 验证索引有效性
  if (subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow >= ptr->sampTypeCount()) {
    QMessageBox::critical(this, tr("错误"), "数据库错误！索引超出范围！");
    this->setEnabled(false);
    return;
  }

  this->setEnabled(true);

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto idx = fittingIndex(subItemRow, sampTypeRow);
  FittingPtr fitting;
  if (fittingMap.contains(idx)) {
    fitting = fittingMap[idx];
    bindPointsToFitting(fitting);

    ui->wgtGraphics->setFitting(fitting);
    std::vector<double> xVect, yVect;
    fitting->getCalibData(xVect, yVect);

    std::size_t k = std::min({xVect.size(), yVect.size(), std::size_t(16)});
    for (int i = 0; i < k; i++) {
      m_calibModel->setData(m_calibModel->index(i, 0), xVect[i]);
      m_calibModel->setData(m_calibModel->index(i, 1), yVect[i]);
    }
    for (int i = k; i < m_calibModel->rowCount(); i++) {
      m_calibModel->setData(m_calibModel->index(i, 0), 0);
      m_calibModel->setData(m_calibModel->index(i, 1), 0);
    }

    auto model = fitting->toCalibModel();
    if (model) {
      model->setDomain(fitting->m_lineMin, fitting->m_lineMax);
      model->setPoint(xVect, yVect);
      const std::string doc = model->toString();
      setParameterText(
          QString::fromUtf8(doc.c_str(), static_cast<int>(doc.size())));
      this->displayFittingModelInfo(fitting);

    } else {
      calibfit::FittingAlgo algo = calibfit::FittingAlgo::Linear;
      int algoIdx = ui->cbbFittingAlgo->currentIndex();
      if (algoIdx >= 0 && algoIdx < m_algoOptions.size())
        algo = m_algoOptions[algoIdx].algo;
      // 创建一个新拟合数据
      fitting.reset(new FittingPo);
      fitting->m_id = -1;
      fitting->m_calibMethod = algo;
      fitting->m_subItemPtr = subItem;
      fitting->m_sampTypePtr = sampType;
      fittingMap[idx] = fitting;
      bindPointsToFitting(fitting);
      // emit valueChange();

      ui->wgtGraphics->clearAll();
      setParameterText(QString());
      this->on_btnClearFP_clicked();
      this->displayFittingModelInfo(nullptr);
    }
  }

  int targetIndex = findAlgoIndex(fitting->m_calibMethod);
  if (targetIndex >= 0) {
    {
      QSignalBlocker blocker(ui->cbbFittingAlgo);
      ui->cbbFittingAlgo->setCurrentIndex(targetIndex);
    }
    on_cbbFittingAlgo_currentIndexChanged(targetIndex);
  }
}

void CalibPageWgt::on_cbbFittingAlgo_currentIndexChanged(int index) {
  if (index < 0 || index >= m_algoOptions.size())
    return;

  // 取出相关重要数据
  const auto &opt = m_algoOptions[index];
  const auto algo = opt.algo;

  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();

  // 验证索引有效性
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= ptr->sampTypeCount()) {
    return;
  }
  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);

  // 取出拟合数据
  auto fitIdx = fittingIndex();
  auto &fittingMap = DataSrv::instance().fittingMap();
  if (!fittingMap.contains(fitIdx)) {
    LOG_DEBUG << "Dont contains " << fitIdx;
    return;
  }

  auto fitting = fittingMap[fitIdx];
  if (fitting->m_calibMethod == algo) {
    auto model = fitting->toCalibModel();
    if (model) {
      model->setDomain(fitting->m_lineMin, fitting->m_lineMax);
      const std::string doc = model->toString();
      setParameterText(
          QString::fromUtf8(doc.c_str(), static_cast<int>(doc.size())));
      ui->wgtGraphics->setFitting(fitting);
    }
  } else {
    ui->wgtGraphics->clearAll();
    setParameterText(QString());
  }

  m_currentFormulaIcon = opt.iconName;
  updateFormulaPixmap();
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
  ui->tableViewSolubility->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  m_reactivityModel = new QStandardItemModel(16, 4, this);
  m_reactivityModel->setHeaderData(0, Qt::Horizontal, tr("浓度"));
  m_reactivityModel->setHeaderData(1, Qt::Horizontal, tr("反应度"));
  m_reactivityModel->setHeaderData(2, Qt::Horizontal, tr("计算反应度"));
  m_reactivityModel->setHeaderData(3, Qt::Horizontal, tr("偏差%"));
  ui->tableViewReactivity->setModel(m_reactivityModel);
  ui->tableViewReactivity->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  installCopyShortcut(ui->tableViewCalib);
  installCopyShortcut(ui->tableViewVerify);
  installCopyShortcut(ui->tableViewSolubility);
  installCopyShortcut(ui->tableViewReactivity);

  ui->sbxLineMin->setRange(0, 1000000);
  ui->sbxLineMax->setRange(0, 1000000);
  connect(
      ui->sbxLineMin, qOverload<int>(&QSpinBox::valueChanged), this,
      [this](int) { handleLineRangeEdit(true); }, Qt::UniqueConnection);
  connect(
      ui->sbxLineMax, qOverload<int>(&QSpinBox::valueChanged), this,
      [this](int) { handleLineRangeEdit(false); }, Qt::UniqueConnection);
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

void CalibPageWgt::displayFittingModelInfo(FittingPtr fitPtr) {
  syncLineRangeControls(fitPtr);
  if (!fitPtr) {
    setParameterText(QString());
    ui->ledBiasR->clear();
    for (int i = 0; i < m_calibModel->rowCount(); i++) {
      m_solubilityModel->setData(m_solubilityModel->index(i, 0), 0);
      m_solubilityModel->setData(m_solubilityModel->index(i, 1), 0);
      m_solubilityModel->setData(m_solubilityModel->index(i, 2), 0);
      m_solubilityModel->setData(m_solubilityModel->index(i, 3), 0);

      m_reactivityModel->setData(m_reactivityModel->index(i, 0), 0);
      m_reactivityModel->setData(m_reactivityModel->index(i, 1), 0);
      m_reactivityModel->setData(m_reactivityModel->index(i, 2), 0);
      m_reactivityModel->setData(m_reactivityModel->index(i, 3), 0);
    }
    return;
  }

  auto model = fitPtr->toCalibModel();
  if (!model) {
    LOG_INFO << "model is null";
    return;
  }

  // 1.拟合参数
  const std::string doc = model->toString();
  setParameterText(
      QString::fromUtf8(doc.c_str(), static_cast<int>(doc.size())));

  // 2.偏差结果
  const double value = fitPtr->m_deviationR;
  ui->ledBiasR->setText(QString::number(value, 'f', 6));
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    auto x = m_calibModel->data(m_calibModel->index(i, 0)).toDouble();
    auto y = m_calibModel->data(m_calibModel->index(i, 1)).toDouble();

    if (x == 0 && y == 0) {
      m_solubilityModel->setData(m_solubilityModel->index(i, 0), 0);
      m_solubilityModel->setData(m_solubilityModel->index(i, 1), 0);
      m_solubilityModel->setData(m_solubilityModel->index(i, 2), 0);
      m_solubilityModel->setData(m_solubilityModel->index(i, 3), 0);

      m_reactivityModel->setData(m_reactivityModel->index(i, 0), 0);
      m_reactivityModel->setData(m_reactivityModel->index(i, 1), 0);
      m_reactivityModel->setData(m_reactivityModel->index(i, 2), 0);
      m_reactivityModel->setData(m_reactivityModel->index(i, 3), 0);
      continue;
    }

    auto cx = model->inverse(y);
    auto cy = model->forward(x);

    LOG_DEBUG << x << y << cx << cy;

    // 防止除零错误
    double dx = 0.0, dy = 0.0;
    if (!qFuzzyIsNull(cx)) {
      dx = (x > cx ? x / cx : cx / x) * 100 - 100;
    }
    if (!qFuzzyIsNull(cy)) {
      dy = (y > cy ? y / cy : cy / y) * 100 - 100;
    }

    QString dxStr = QString::number(dx, 'f', 2) + '%';
    QString dyStr = QString::number(dy, 'f', 2) + '%';

    m_solubilityModel->setData(m_solubilityModel->index(i, 0), y);
    m_solubilityModel->setData(m_solubilityModel->index(i, 1), x);
    m_solubilityModel->setData(m_solubilityModel->index(i, 2), cx);
    m_solubilityModel->setData(m_solubilityModel->index(i, 3), dxStr);

    m_reactivityModel->setData(m_reactivityModel->index(i, 0), x);
    m_reactivityModel->setData(m_reactivityModel->index(i, 1), y);
    m_reactivityModel->setData(m_reactivityModel->index(i, 2), cy);
    m_reactivityModel->setData(m_reactivityModel->index(i, 3), dyStr);
  }
}

std::shared_ptr<calibfit::PcModelAdapter> CalibPageWgt::currentFitModel() {
  auto comboIdx = ui->cbbFittingAlgo->currentIndex();
  if (comboIdx < 0 || comboIdx >= m_algoOptions.size())
    return nullptr;

  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();

  // 验证索引有效性
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= ptr->sampTypeCount()) {
    QMessageBox::warning(this, tr("错误"), tr("索引超出范围！"));
    return nullptr;
  }

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto key = fittingIndex(subItemRow, sampTypeRow);
  auto &fittingMap = DataSrv::instance().fittingMap();
  if (!fittingMap.contains(key))
    return nullptr;

  FittingPtr fitting = fittingMap[key];
  if (fitting->m_calibPara.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
    return nullptr;
  }

  auto model = fitting->toCalibModel();
  if (!model) {
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
    return nullptr;
  }
  model->setDomain(fitting->m_lineMin, fitting->m_lineMax);
  return model;
}

QString CalibPageWgt::fittingIndex(int subIndex, int sampIndex) {
  if (subIndex == -1)
    subIndex = ui->listSubItem->currentRow();
  if (sampIndex == -1)
    sampIndex = ui->listSampType->currentRow();

  if (subIndex < 0)
    subIndex = 0;
  if (sampIndex < 0)
    sampIndex = 0;

  return QStringLiteral("%1-%2").arg(subIndex).arg(sampIndex);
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

  for (int row = 0; row < rowCount; ++row) {
    const double x =
        m_calibModel->data(m_calibModel->index(row, 0), Qt::EditRole)
            .toDouble();
    const double y =
        m_calibModel->data(m_calibModel->index(row, 1), Qt::EditRole)
            .toDouble();
    if (qFuzzyIsNull(x) && qFuzzyIsNull(y))
      break;
    xs.push_back(x);
    ys.push_back(y);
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
      m_calibModel->setData(m_calibModel->index(i, j), 0);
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
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    auto x = m_calibModel->data(m_calibModel->index(i, 0), 0).toDouble();
    auto y = m_calibModel->data(m_calibModel->index(i, 1), 0).toDouble();
    if (x == 0 && y == 0)
      break;
    xVect.push_back(x);
    yVect.push_back(y);
  }

  // 拟合
  auto algo = m_algoOptions[comboIdx].algo;
  auto model = std::make_shared<calibfit::PcModelAdapter>();
  model->setDomain(ui->sbxLineMin->value(), ui->sbxLineMax->value());
  if (!model->fit(algo, xVect, yVect)) {
    QMessageBox::warning(this, tr("提示"), tr("拟合失败！"));
    return;
  }

  // 获取项目
  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= ptr->sampTypeCount()) {
    QMessageBox::warning(this, tr("错误"), tr("索引超出范围！"));
    return;
  }

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto fitKey = fittingIndex(subItemRow, sampTypeRow);

  auto &fittingMap = DataSrv::instance().fittingMap();
  if (!fittingMap.contains(fitKey))
    return;

  FittingPtr fitting = fittingMap[fitKey];
  if (!fitting->fromCalibModel(*model)) {
    QMessageBox::warning(this, tr("提示"), tr("模型序列化失败！"));
    return;
  }

  this->syncCalibTableToFitting(fitting, fitKey);

  this->displayFittingModelInfo(fitting);

  ui->wgtGraphics->setFitting(fitting);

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

  for (int i = 0; i < m_calibModel->rowCount(); ++i) {
    double x =
        m_calibModel->data(m_calibModel->index(i, 0), Qt::EditRole).toDouble();
    double y =
        m_calibModel->data(m_calibModel->index(i, 1), Qt::EditRole).toDouble();
    if (qFuzzyIsNull(x))
      continue;
    xy.emplace_back(x, y);
  }

  std::sort(xy.begin(), xy.end(),
            [](auto &a, auto &b) { return a.first < b.first; });

  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    if (i < xy.size()) {
      m_calibModel->setData(m_calibModel->index(i, 0), xy[i].first);
      m_calibModel->setData(m_calibModel->index(i, 1), xy[i].second);
    } else {
      m_calibModel->setData(m_calibModel->index(i, 0), 0);
      m_calibModel->setData(m_calibModel->index(i, 1), 0);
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
  const auto &sampTypes = ptr->sampTypePtrs();
  for (const auto &stPtr : sampTypes) {
    ui->listSampType->addItem(enumToUiString(stPtr->m_sampType));
  }
  ui->listSampType->setCurrentRow(defaultRow);
  ui->listSampType->blockSignals(false);
}

FittingPtr CalibPageWgt::activeFittingPtr() {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  if (ptr.isNull())
    return {};
  const int subItemRow = ui->listSubItem->currentRow();
  const int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size())
    return {};
  if (sampTypeRow < 0 || sampTypeRow >= ptr->sampTypeCount())
    return {};
  const auto key = fittingIndex(subItemRow, sampTypeRow);
  auto &fittingMap = DataSrv::instance().fittingMap();
  auto it = fittingMap.find(key);
  if (it == fittingMap.end())
    return {};
  return it.value();
}

void CalibPageWgt::syncLineRangeControls(const FittingPtr &fitPtr) {
  QSignalBlocker blockMin(ui->sbxLineMin);
  QSignalBlocker blockMax(ui->sbxLineMax);
  const double minValue = fitPtr.isNull() ? 0.0 : fitPtr->m_lineMin;
  const double rawMax =
      fitPtr.isNull() ? 0.0 : static_cast<double>(fitPtr->m_lineMax);
  const double maxValue = std::max(minValue, rawMax);
  const int minRounded = static_cast<int>(std::lround(minValue));
  const int maxRounded = static_cast<int>(std::lround(maxValue));
  ui->sbxLineMin->setValue(minRounded);
  ui->sbxLineMax->setValue(maxRounded);
}

void CalibPageWgt::handleLineRangeEdit(bool fromMin) {
  if (m_lineRangeGuard)
    return;
  m_lineRangeGuard = true;
  int minValue = ui->sbxLineMin->value();
  int maxValue = ui->sbxLineMax->value();
  if (fromMin && minValue > maxValue) {
    ui->sbxLineMax->setValue(minValue);
    maxValue = minValue;
  } else if (!fromMin && maxValue < minValue) {
    ui->sbxLineMin->setValue(maxValue);
    minValue = maxValue;
  }
  m_lineRangeGuard = false;

  auto fitting = activeFittingPtr();
  if (fitting.isNull())
    return;
  fitting->m_lineMin = static_cast<float>(ui->sbxLineMin->value());
  fitting->m_lineMax = static_cast<float>(ui->sbxLineMax->value());
  ui->wgtGraphics->setFitting(fitting);
  emit valueChange();
}
