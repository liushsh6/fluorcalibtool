#include "CalibPageWgt.h"

#include <QBuffer>
#include <QDataStream>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QSortFilterProxyModel>
#include <QValueAxis>

#include "Algorithm/Fitting/AlgoAgent.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "ui_CalibPageWgt.h"

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);

  this->initUi();
  this->initModel();
}

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::onEnter(EPageModel) {
  // 1.初始化界面选择
  ItemPtr ptr = DataSrv::instance().itemPtr();
  this->initAlgo(ptr->m_deviceType);

  ui->listSubItem->blockSignals(true);
  ui->listSubItem->clear();
  for (auto siPtr : ptr->m_subItemPtrVect) {
    ui->listSubItem->addItem(siPtr->m_name);
  }
  ui->listSubItem->setCurrentRow(0);
  ui->listSubItem->blockSignals(false);

  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  const auto &sampTypes = ptr->sampTypePtrs();
  for (const auto &stPtr : sampTypes) {
    ui->listSampType->addItem(enumToUiString(stPtr->m_sampType));
  }
  ui->listSampType->setCurrentRow(0);
  ui->listSampType->blockSignals(false);

  // 2.初始化数据
  for (const auto &fitting : ptr->m_calibrationPtrVect) {
    if (fitting.isNull() || fitting->m_subItemPtr.isNull() ||
        fitting->m_sampTypePtr.isNull()) {
      continue;
    }
    auto idx =
        fittingIndex(fitting->m_subItemPtr->m_id, fitting->m_sampTypePtr->m_id);
    m_fittingMap[idx] = fitting;
  }

  this->onSwitchFitting();
}

void CalibPageWgt::onEnter(EPageModel epm, QVariant var) {
  Q_UNUSED(epm)
  // this->onEnter(e);
  // return;

  QVariantList varList = var.toList();
  int siRow = varList.takeLast().toInt();
  int stRow = varList.takeLast().toInt();

  // 选中实验中选中的项目和样本
  ItemPtr ptr = DataSrv::instance().itemPtr();
  this->initAlgo(ptr->m_deviceType);

  ui->listSubItem->blockSignals(true);
  ui->listSubItem->clear();
  for (auto siPtr : ptr->m_subItemPtrVect) {
    ui->listSubItem->addItem(siPtr->m_name);
  }
  ui->listSubItem->setCurrentRow(stRow);
  ui->listSubItem->blockSignals(false);

  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  const auto &sampTypesEnter = ptr->sampTypePtrs();
  for (const auto &stPtr : sampTypesEnter) {
    ui->listSampType->addItem(enumToUiString(stPtr->m_sampType));
  }
  ui->listSampType->setCurrentRow(siRow);
  ui->listSampType->blockSignals(false);

  // 更新表格数据
  auto fitIdx = fittingIndex();
  if (m_fittingMap.contains(fitIdx)) {
    m_fittingMap[fitIdx]->m_calibPara.clear();
    m_fittingMap[fitIdx]->m_fittingPointVect.clear();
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
  if (!isChangeData()) {
    m_fittingMap.clear();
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

  m_fittingMap.clear();

  return true;
}

void CalibPageWgt::save() {
  FittingPtrVect fitVect;
  ItemPtr item = DataSrv::instance().itemPtr();
  for (auto fitting : m_fittingMap.values()) {
    fitVect.append(fitting);
    if (fitting->m_id == -1) {
      if (!item.isNull()) {
        item->addCalibration(fitting);
      }
    }
  }
  qx::dao::save(fitVect);

  IPageWidget::save();
}

void CalibPageWgt::giveUp() { IPageWidget::giveUp(); }

void CalibPageWgt::onSwitchFitting() {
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
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto idx = fittingIndex(subItem->m_id, sampType->m_id);
  FittingPtr fitting;
  if (m_fittingMap.contains(idx)) {
    fitting = m_fittingMap[idx];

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

    auto fitModel =
        calib::create(fitting->m_calibMethon, ui->sbxPower->value());
    if (fitModel->deserialise(fitting->m_calibPara)) {
      fitModel->setSearchRange(subItem->m_lineMin, subItem->m_lineMax);

      ui->textBrowser->setPlainText(
          QString::fromStdString(fitModel->toString()));
      this->calcDeviation(fitModel);
    }
  } else {
    auto algoIdx = ui->cbbFittingAlgo->currentIndex();
    auto algo = static_cast<calib::FiitingAlgo>(algoIdx);
    // 创建一个新拟合数据
    fitting.reset(new FittingPo);
    fitting->m_id = -1;
    fitting->m_calibMethon = algo;
    fitting->m_subItemPtr = subItem;
    fitting->m_sampTypePtr = sampType;
    m_fittingMap[idx] = fitting;
    // emit valueChange();

    ui->wgtGraphics->clearAll();
    ui->textBrowser->clear();
    this->on_btnClearFP_clicked();
  }

  if (ui->cbbFittingAlgo->currentIndex() == (int)fitting->m_calibMethon) {
    ui->cbbFittingAlgo->setCurrentIndex((int)fitting->m_calibMethon);
    this->on_cbbFittingAlgo_currentIndexChanged((int)fitting->m_calibMethon);
  } else {
    ui->cbbFittingAlgo->setCurrentIndex((int)fitting->m_calibMethon);
  }
}

void CalibPageWgt::on_cbbFittingAlgo_currentIndexChanged(int index) {
  static QStringList funcStr = {
      "1.line.svg",         "2.poly.svg",       "3.spline.svg",
      "4.log4p.svg",        "5.log5p.svg",      "6.exp5p.svg",
      "7.multiline.svg",    "8.poly5p.svg",     "9.logistic.svg",
      "10.MMFModel.svg",    "11.logarithm.svg", "12.power.svg",
      "13.exponentail.svg", "14.hill.svg"

  };

  // 界面部分功能使能
  auto algo = static_cast<calib::FiitingAlgo>(index);
  switch (algo) {

#if 0
    case calib::FiitingAlgo::Linear:
    case calib::FiitingAlgo::Logistic4P:
    case calib::FiitingAlgo::Logistic5P:
    case calib::FiitingAlgo::Logistic5PExp:
    case calib::FiitingAlgo::Spline:
    case calib::FiitingAlgo::Ploynomial5P:

    case calib::FiitingAlgo::Logistic3P:
    case calib::FiitingAlgo::MMFModel:
    case calib::FiitingAlgo::Logarithm:
    case calib::FiitingAlgo::Power:
    case calib::FiitingAlgo::Exponential:
    case calib::FiitingAlgo::Hill:
      // ui->sbxNumOfStep->setEnabled(false);
      ui->sbxPower->setEnabled(false);
      break;
    case calib::FiitingAlgo::MultiLine:
      // ui->sbxNumOfStep->setEnabled(true);
      ui->sbxPower->setEnabled(false);
      break;
    case calib::FiitingAlgo::Ploynomial:
      // ui->sbxNumOfStep->setEnabled(false);
      ui->sbxPower->setEnabled(true);
      break;

#endif
  }

  auto fitIdx = fittingIndex();
  if (!m_fittingMap.contains(fitIdx)) {
    LOG_DEBUG << "Dont contains " << fitIdx;
    return;
  }

  auto fitting = m_fittingMap[fitIdx];
  if (fitting->m_calibMethon == algo) {
    ui->wgtGraphics->setFitting(fitting);

    auto fitModel =
        calib::create(fitting->m_calibMethon, ui->sbxPower->value());
    if (fitModel && fitModel->deserialise(fitting->m_calibPara))
      ui->textBrowser->setPlainText(
          QString::fromStdString(fitModel->toString()));
  } else {
    ui->wgtGraphics->clearAll();
    ui->textBrowser->clear();
  }

  if (funcStr.size() > index && index >= 0) {
    QPixmap pixmap(QString(":/Res/algo/%1").arg(funcStr[index]));
    ui->lblFunc->setPixmap(pixmap);
  }
}

void CalibPageWgt::initUi() {
  connect(ui->listSubItem, &QListWidget::currentRowChanged, this,
          &CalibPageWgt::onSwitchFitting);
  connect(ui->listSampType, &QListWidget::currentRowChanged, this,
          &CalibPageWgt::onSwitchFitting);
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
      0, delegate = new DoubleSpinBoxDelegate(6));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewCalib->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6));
  delegate->setRange(0, 65535 * 100);

  m_verifyModel = new QStandardItemModel(20, 2, this);
  m_verifyModel->setHeaderData(0, Qt::Horizontal, tr("反应度"));
  m_verifyModel->setHeaderData(1, Qt::Horizontal, tr("浓度"));

  ui->tableViewVerify->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewVerify->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6));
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
}

void CalibPageWgt::initAlgo(DeviceType dev) {
  ui->cbbFittingAlgo->blockSignals(true);
  ui->cbbFittingAlgo->clear();

  // calib::FiitingAlgo::Linear;
  ui->cbbFittingAlgo->addItem(tr("1.直线拟合"));
  ui->cbbFittingAlgo->addItem(tr("2.多项式"));
  ui->cbbFittingAlgo->addItem(tr("3.三次样条"));
  ui->cbbFittingAlgo->addItem(tr("4.逻辑斯蒂4参数"));
  ui->cbbFittingAlgo->addItem(tr("5.逻辑斯蒂5参数"));
  ui->cbbFittingAlgo->addItem(tr("6.逻辑斯蒂5参数exp"));
  ui->cbbFittingAlgo->addItem(tr("7.分段线性"));
  ui->cbbFittingAlgo->addItem(tr("8.多项式5点法"));

  if (dev == DeviceType::DT_Fluor) {
    ui->cbbFittingAlgo->addItem(tr("9.逻辑斯蒂3参数"));
    ui->cbbFittingAlgo->addItem(tr("10.四参数增长模型"));
    ui->cbbFittingAlgo->addItem(tr("11.对数拟合"));
    ui->cbbFittingAlgo->addItem(tr("12.幂函数拟合"));
    ui->cbbFittingAlgo->addItem(tr("13.指数拟合"));
    ui->cbbFittingAlgo->addItem(tr("14.希尔曲线拟合"));
    // ui->cbbFittingAlgo->addItem(tr("15.直线回归"));
  }
  ui->cbbFittingAlgo->blockSignals(false);
}

void CalibPageWgt::calcDeviation(FitModelPtr fmPtr) {
  if (fmPtr) {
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

      auto cx = fmPtr->inverse(y);
      auto cy = fmPtr->predict(x);

      LOG_DEBUG << x << y << cx << cy;

      auto dx = (x > cx ? x / cx : cx / x) * 100 - 100;
      auto dy = (y > cy ? y / cy : cy / y) * 100 - 100;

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

  // for (int i = 0; i < m_solubilityModel->rowCount(); i++) {
  //   m_solubilityModel->setData(m_solubilityModel->index(i, 0), 0);
  //   m_solubilityModel->setData(m_solubilityModel->index(i, 1), 0);
  //   m_solubilityModel->setData(m_solubilityModel->index(i, 2), 0);
  //   m_solubilityModel->setData(m_solubilityModel->index(i, 3), 0);
  // }

  // for (int i = 0; i < m_reactivityModel->rowCount(); i++) {
  //   m_reactivityModel->setData(m_reactivityModel->index(i, 0), 0);
  //   m_reactivityModel->setData(m_reactivityModel->index(i, 1), 0);
  //   m_reactivityModel->setData(m_reactivityModel->index(i, 2), 0);
  //   m_reactivityModel->setData(m_reactivityModel->index(i, 3), 0);
  // }
}

FitModelPtr CalibPageWgt::currentFitModel() {
  auto algo =
      static_cast<calib::FiitingAlgo>(ui->cbbFittingAlgo->currentIndex());

  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto idx = fittingIndex(subItem->m_id, sampType->m_id);
  if (!m_fittingMap.contains(idx))
    return nullptr;

  FittingPtr fitting = m_fittingMap[idx];
  if (fitting->m_calibPara.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
    return nullptr;
  }

  auto fitModel = calib::create(algo);
  fitModel->setSearchRange(subItem->m_lineMin, subItem->m_lineMax);
  if (!fitModel->deserialise(fitting->m_calibPara)) {
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
    return nullptr;
  }
  return fitModel;
}

QString CalibPageWgt::fittingIndex(int siId, int stId) {
  if (siId == -1 || stId == -1) {
    ItemPtr ptr = DataSrv::instance().itemPtr();
    int subItemRow = ui->listSubItem->currentRow();
    int sampTypeRow = ui->listSampType->currentRow();

    if (subItemRow == -1 || sampTypeRow == -1) {
      siId = 0;
      stId = 0;
    } else {
      auto subItem = ptr->m_subItemPtrVect[subItemRow];
      auto sampType = ptr->sampTypeAt(sampTypeRow);
      siId = subItem->m_id;
      stId = sampType->m_id;
    }
  }

  return QString("%1-%2").arg(siId).arg(stId);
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
  auto algo =
      static_cast<calib::FiitingAlgo>(ui->cbbFittingAlgo->currentIndex());
  auto fitModel = calib::create(algo, ui->sbxPower->value());
  if (fitModel == nullptr)
    return;

  // auto *proxy = new QSortFilterProxyModel(this);
  // proxy->setSourceModel(m_calibModel);
  // proxy->setSortRole(Qt::DisplayRole);
  // proxy->setDynamicSortFilter(true);
  // ui->tableViewVerify->setModel(proxy);
  // proxy->sort(0, Qt::AscendingOrder);

  std::vector<double> xVect, yVect;
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    auto x = m_calibModel->data(m_calibModel->index(i, 0), 0).toDouble();
    auto y = m_calibModel->data(m_calibModel->index(i, 1), 0).toDouble();
    if (x == 0 && y == 0)
      break;
    xVect.push_back(x);
    yVect.push_back(y);
  }

  // 拟合
  if (!fitModel->fit(xVect, yVect)) {
    QMessageBox::warning(this, tr("提示"), tr("拟合失败！"));
    return;
  }

  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto idx = fittingIndex(subItem->m_id, sampType->m_id);

  if (!m_fittingMap.contains(idx))
    return;

  FittingPtr fitting = m_fittingMap[idx];
  fitting->m_calibMethon = algo;
  fitting->m_calibPara = fitModel->serialise();
  fitting->setCalibData(xVect, yVect);

  fitModel->setSearchRange(subItem->m_lineMin, subItem->m_lineMax);
  this->calcDeviation(fitModel);
  ui->wgtGraphics->setFitting(fitting);
  ui->textBrowser->setPlainText(QString::fromStdString(fitModel->toString()));

  emit valueChange();
}

void CalibPageWgt::on_btnCalcX_clicked() {
  auto fitModel = currentFitModel();
  if (fitModel == nullptr)
    return;

  for (int i = 0; i < 20; i++) {
    auto y = m_verifyModel->data(m_verifyModel->index(i, 0)).toDouble();
    if (y == 0)
      break;

    auto x = fitModel->inverse(y);
    m_verifyModel->setData(m_verifyModel->index(i, 1), x);
  }
}

void CalibPageWgt::on_btnCalcY_clicked() {
  auto fitModel = currentFitModel();
  if (fitModel == nullptr)
    return;

  for (int i = 0; i < 20; i++) {
    auto x = m_verifyModel->data(m_verifyModel->index(i, 1)).toDouble();
    if (x == 0)
      break;

    auto y = fitModel->predict(x);
    m_verifyModel->setData(m_verifyModel->index(i, 0), y);
  }
}

void CalibPageWgt::on_btnAutoSort_clicked() {
  std::vector<std::pair<double, double>> xy;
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
