#include "CalibPageWgt.h"

#include <QBuffer>
#include <QDataStream>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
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
  ui->listSubItem->blockSignals(true);
  ui->listSubItem->clear();
  for (auto siPtr : ptr->m_subItemPtrVect) {
    ui->listSubItem->addItem(siPtr->m_name);
  }
  ui->listSubItem->setCurrentRow(0);
  ui->listSubItem->blockSignals(false);

  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  for (auto stPtr : ptr->m_sampTypePtrVect) {
    ui->listSampType->addItem(enumToUiString(stPtr->m_sampType));
  }
  ui->listSampType->setCurrentRow(0);
  ui->listSampType->blockSignals(false);

  // 2.初始化数据
  for (auto subItem : ptr->m_subItemPtrVect) {
    for (auto fitting : subItem->m_fittingPtrVect) {
      // fitting->m_subItemPtr = subItem;
      auto idx = fittingIndex(subItem->m_id, fitting->m_sampTypePtr->m_id);
      m_fittingMap[idx] = fitting;
    }
  }

  this->onSwitchFitting();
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
    this->save();  // 执行保存逻辑
  } else if (msgBox.clickedButton() == btnExit) {
    this->giveUp();  // 退出而不保存
  } else if (msgBox.clickedButton() == btnEdit) {
    return false;  // 不退出
  }

  m_fittingMap.clear();

  return true;
}

void CalibPageWgt::save() {
  FittingPtrVect fitVect;
  for (auto fitting : m_fittingMap.values()) {
    fitVect.append(fitting);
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
  auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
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

    auto fitModel =
        calib::create(fitting->m_calibMethon, ui->sbxNumOfStep->value(),
                      ui->sbxPower->value());
    if (fitModel->deserialise(fitting->m_calibPara))
      ui->textBrowser->setPlainText(
          QString::fromStdString(fitModel->toString()));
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

  //
}

void CalibPageWgt::on_cbbFittingAlgo_currentIndexChanged(int index) {
  static QStringList funcStr = {"1.line.svg",     "2.poly.svg",  "3.spline.svg",
                                "4.log4p.svg",    "5.log5p.svg", "6.exp5p.svg",
                                "7.multiline.svg"};

  QPixmap pixmap(QString(":/Res/algo/%1").arg(funcStr[index]));
  ui->lblFunc->setPixmap(pixmap);

  // 界面部分功能使能
  auto algo = static_cast<calib::FiitingAlgo>(index);
  switch (algo) {
    case calib::FiitingAlgo::Linear:
    case calib::FiitingAlgo::Logistic4P:
    case calib::FiitingAlgo::Logistic5P:
    case calib::FiitingAlgo::Logistic5PExp:
    case calib::FiitingAlgo::Spline:
      ui->sbxNumOfStep->setEnabled(false);
      ui->sbxPower->setEnabled(false);
      break;
    case calib::FiitingAlgo::MultiLine:
      ui->sbxNumOfStep->setEnabled(true);
      ui->sbxPower->setEnabled(false);
      break;
    case calib::FiitingAlgo::Ploynomial:
      ui->sbxNumOfStep->setEnabled(false);
      ui->sbxPower->setEnabled(true);
      break;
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
  delegate->setRange(0, 99999);
  ui->tableViewCalib->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6));
  delegate->setRange(0, 99999);

  m_verifyModel = new QStandardItemModel(20, 2, this);
  m_verifyModel->setHeaderData(0, Qt::Horizontal, tr("反应度"));
  m_verifyModel->setHeaderData(1, Qt::Horizontal, tr("浓度"));

  ui->tableViewVerify->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6));
  delegate->setRange(0, 99999);
  ui->tableViewVerify->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6));
  delegate->setRange(0, 99999);
  ui->tableViewVerify->setModel(m_verifyModel);
  ui->tableViewVerify->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  on_btnClear_clicked();
  on_btnClearFP_clicked();
}

QSharedPointer<calib::FitModel> CalibPageWgt::currentFitModel() {
  auto algo =
      static_cast<calib::FiitingAlgo>(ui->cbbFittingAlgo->currentIndex());

  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
  auto idx = fittingIndex(subItem->m_id, sampType->m_id);
  if (!m_fittingMap.contains(idx)) return nullptr;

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

QString CalibPageWgt::fittingIndex(int si, int st) {
  if (si == -1 || st == -1) {
    ItemPtr ptr = DataSrv::instance().itemPtr();
    int subItemRow = ui->listSubItem->currentRow();
    int sampTypeRow = ui->listSampType->currentRow();

    if (subItemRow == -1 || sampTypeRow == -1) {
      si = 0;
      st = 0;
    } else {
      auto subItem = ptr->m_subItemPtrVect[subItemRow];
      auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
      si = subItem->m_id;
      st = sampType->m_id;
    }
  }

  return QString("%1-%2").arg(si).arg(st);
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
  auto fitModel =
      calib::create(algo, ui->sbxNumOfStep->value(), ui->sbxPower->value());
  if (fitModel == nullptr) return;

  std::vector<double> xVect, yVect;
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    auto x = m_calibModel->data(m_calibModel->index(i, 0), 0).toDouble();
    auto y = m_calibModel->data(m_calibModel->index(i, 1), 0).toDouble();
    if (x == 0 && y == 0) break;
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
  auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
  auto idx = fittingIndex(subItem->m_id, sampType->m_id);

  if (!m_fittingMap.contains(idx)) return;

  FittingPtr fitting = m_fittingMap[idx];
  fitting->m_calibMethon = algo;
  fitting->m_calibPara = fitModel->serialise();
  fitting->setCalibData(xVect, yVect);

  ui->wgtGraphics->setFitting(fitting);
  ui->textBrowser->setPlainText(QString::fromStdString(fitModel->toString()));

  emit valueChange();
}

void CalibPageWgt::on_btnCalcX_clicked() {
  auto fitModel = currentFitModel();
  if (fitModel == nullptr) return;

  for (int i = 0; i < 20; i++) {
    auto y = m_verifyModel->data(m_verifyModel->index(i, 0)).toDouble();
    if (y == 0) break;

    auto x = fitModel->inverse(y);
    m_verifyModel->setData(m_verifyModel->index(i, 1), x);
  }
}

void CalibPageWgt::on_btnCalcY_clicked() {
  auto fitModel = currentFitModel();
  if (fitModel == nullptr) return;

  for (int i = 0; i < 20; i++) {
    auto x = m_verifyModel->data(m_verifyModel->index(i, 1)).toDouble();
    if (x == 0) break;

    auto y = fitModel->predict(x);
    m_verifyModel->setData(m_verifyModel->index(i, 0), y);
  }
}
