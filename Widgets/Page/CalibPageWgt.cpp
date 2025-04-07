#include "CalibPageWgt.h"

#include "Common/GlobalData.h"
#include "Common/GlobalEnum.h"
#include "Database/Po/ItemPo.h"
#include "Database/Po/RangePo.h"
#include "MVD/Delegate/DoubleSpinBoxDelegate.h"
#include "MVD/Delegate/SpinBoxDelegate.h"
#include "NetWork/Protocol/CalibMeas.h"
#include "Public/NetWork/TcpSocket.h"
#include "ui_CalibPageWgt.h"

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);

  ui->splitter->setSizes({250, 1000});

  createSocket();
  createDataGui();
}

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::showEvent(QShowEvent *e) {
  auto igPtr = GlobalData::instance().getItemGroup();

  auto cbbIdx = ui->cbbCalibType->findData((char)igPtr->m_calibMethon);
  ui->cbbCalibType->setCurrentIndex(cbbIdx);

  LOG_INFO << "item size:" << igPtr->m_itemPtrVect.size();

  while (ui->toolBox->count() > 1) {
    ui->toolBox->removeItem(1);
    ui->tabWidget->removeTab(1);
  }

  for (auto itemPtr : igPtr->m_itemPtrVect) {
    if (itemPtr->m_itemType != ItemPo::IT_T1 && !itemPtr->m_isDelete) {
      //[1]
      const auto &wgtSet = m_itemWidgetMap.value(itemPtr->m_itemType);
      ui->tabWidget->insertTab(itemPtr->m_itemType, wgtSet.m_tabWidget,
                               wgtSet.m_icon, wgtSet.m_name);
      ui->toolBox->addItem(wgtSet.m_toolBox, wgtSet.m_icon, wgtSet.m_name);
    }
    //[2]
    setItemEditData(itemPtr);
  }

  QWidget::showEvent(e);
}

void CalibPageWgt::hideEvent(QHideEvent *e) { QWidget::hideEvent(e); }

void CalibPageWgt::createSocket() {
  ui->lblNetSta->setStyleSheet("background-color:red");
  connect(&TcpSocket::instance(), &TcpSocket::stateChanged, this,
          &CalibPageWgt::stateChanged);
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &CalibPageWgt::frameReady);
}

void CalibPageWgt::createDataGui() {
  ui->cbbCalcT1->addItem("C", ItemPo::CT_C);

  ui->cbbCalcT1->addItem("T1", ItemPo::CT_T1);
  ui->cbbCalcT1->addItem("C/T1", ItemPo::CT_C_T1);
  ui->cbbCalcT1->addItem("T1/C", ItemPo::CT_T1_C);

  ui->cbbCalcT1->addItem("T2", ItemPo::CT_T2);
  ui->cbbCalcT1->addItem("C/T2", ItemPo::CT_C_T2);
  ui->cbbCalcT1->addItem("T2/C", ItemPo::CT_T2_C);
  ui->cbbCalcT1->addItem("T1/T2", ItemPo::CT_T1_T2);
  ui->cbbCalcT1->addItem("T2/T1", ItemPo::CT_T2_T1);

  ui->cbbCalcT1->addItem("T3", ItemPo::CT_T3);
  ui->cbbCalcT1->addItem("C/T3", ItemPo::CT_C_T3);
  ui->cbbCalcT1->addItem("T3/C", ItemPo::CT_T3_C);
  ui->cbbCalcT1->addItem("T1/T3", ItemPo::CT_T1_T3);
  ui->cbbCalcT1->addItem("T3/T1", ItemPo::CT_T3_T1);
  ui->cbbCalcT1->addItem("T2/T3", ItemPo::CT_T2_T3);
  ui->cbbCalcT1->addItem("T3/T2", ItemPo::CT_T3_T2);

  m_itemWidgetMap = {{ItemPo::IT_T1,
                      {QString::fromLocal8Bit("项目T1"), QIcon(),
                       ui->toolBox->widget(0), ui->tabWidget->widget(0)}},
                     {ItemPo::IT_T2,
                      {QString::fromLocal8Bit("项目T2"), QIcon(),
                       ui->toolBox->widget(1), ui->tabWidget->widget(1)}},
                     {ItemPo::IT_T3,
                      {QString::fromLocal8Bit("项目T3"), QIcon(),
                       ui->toolBox->widget(2), ui->tabWidget->widget(2)}}};

  // [1]
  m_rangeModelT1 = new QStandardItemModel(6, 3, this);
  m_rangeModelT2 = new QStandardItemModel(6, 3, this);
  m_rangeModelT3 = new QStandardItemModel(6, 3, this);

  ui->tableVRangeT1->setModel(m_rangeModelT1);
  ui->tableVRangeT2->setModel(m_rangeModelT2);
  ui->tableVRangeT3->setModel(m_rangeModelT3);

  for (auto *view : {ui->tableVRangeT1, ui->tableVRangeT2, ui->tableVRangeT3}) {
    view->setItemDelegateForColumn(0, new SpinBoxDelegate());
    view->setItemDelegateForColumn(1, new SpinBoxDelegate());
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  }

  for (auto *model : {m_rangeModelT1, m_rangeModelT2, m_rangeModelT3}) {
    model->setHeaderData(0, Qt::Horizontal, QString::fromLocal8Bit("最小值"));
    model->setHeaderData(1, Qt::Horizontal, QString::fromLocal8Bit("最大值"));
    model->setHeaderData(2, Qt::Horizontal, QString::fromLocal8Bit("标签"));
  }

  m_calibModel = new QStandardItemModel(5, 6, this);
  m_calibModel->setHeaderData(0, Qt::Horizontal,
                              QString::fromLocal8Bit("T1反应度"));
  m_calibModel->setHeaderData(1, Qt::Horizontal,
                              QString::fromLocal8Bit("T1溶度"));
  m_calibModel->setHeaderData(2, Qt::Horizontal,
                              QString::fromLocal8Bit("T2反应度"));
  m_calibModel->setHeaderData(3, Qt::Horizontal,
                              QString::fromLocal8Bit("T2溶度"));
  m_calibModel->setHeaderData(4, Qt::Horizontal,
                              QString::fromLocal8Bit("T3反应度"));
  m_calibModel->setHeaderData(5, Qt::Horizontal,
                              QString::fromLocal8Bit("T3溶度"));
  ui->tableViewCalib->setItemDelegate(new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setModel(m_calibModel);
  ui->tableViewCalib->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  m_verifyModel = new QStandardItemModel(5, 2, this);
  m_verifyModel->setHeaderData(0, Qt::Horizontal,
                               QString::fromLocal8Bit("反应度"));
  m_verifyModel->setHeaderData(1, Qt::Horizontal,
                               QString::fromLocal8Bit("溶度"));
  ui->tableViewVerify->setItemDelegate(new DoubleSpinBoxDelegate());
  ui->tableViewVerify->setModel(m_verifyModel);
  ui->tableViewVerify->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  // [2]
  ui->cbbCalibType->addItem(
      QString::fromLocal8Bit("1点线性法"),
      static_cast<char>(ECalibrateMethod::OnePointLinear));
  ui->cbbCalibType->addItem(
      QString::fromLocal8Bit("2点线性法"),
      static_cast<char>(ECalibrateMethod::TwoPointLinear));
  ui->cbbCalibType->addItem(
      QString::fromLocal8Bit("5点非线性逻辑法"),
      static_cast<char>(ECalibrateMethod::FivePointLogic));
  ui->cbbCalibType->addItem(
      QString::fromLocal8Bit("4点非线性逻辑法"),
      static_cast<char>(ECalibrateMethod::FourPointLogic));
  ui->cbbCalibType->addItem(QString::fromLocal8Bit("5点非线性指数法"),
                            static_cast<char>(ECalibrateMethod::FivePointExp));
  ui->cbbCalibType->addItem(QString::fromLocal8Bit("5点非线性多项式法"),
                            static_cast<char>(ECalibrateMethod::FivePointPoly));
}

void CalibPageWgt::setItemEditData(const ItemPtr itemPtr) {
  switch (itemPtr->m_itemType) {
    case ItemPo::IT_T1: {
      ui->letNameT1->setText(itemPtr->m_name);
      ui->letUnitT1->setText(itemPtr->m_unit);
      ui->cbbDecimalT1->setCurrentIndex(itemPtr->m_decimal);
      ui->cbbCalcT1->setCurrentIndex(itemPtr->m_calcType);
      ui->dsbxLineMinT1->setValue(itemPtr->m_lineMin);
      ui->dsbxLineMaxT1->setValue(itemPtr->m_lineMax);

      int i = 0;
      for (const auto &rangePo : itemPtr->m_rangePtrVect) {
        ui->tableVRangeT1->setRowHidden(i, rangePo->m_isDelete);
        m_rangeModelT1->setData(m_rangeModelT1->index(i, 0),
                                rangePo->m_minValue);
        m_rangeModelT1->setData(m_rangeModelT1->index(i, 1),
                                rangePo->m_maxValue);
        m_rangeModelT1->setData(m_rangeModelT1->index(i, 2), rangePo->m_label);
        i++;
      }

    } break;
    case ItemPo::IT_T2: {
    } break;
    case ItemPo::IT_T3: {
    } break;
    default:
      break;
  }
}

void CalibPageWgt::on_btnStartMeasure_clicked() {}

void CalibPageWgt::on_pushButton_clicked() {
  CalibMeasRqs rqs;
  rqs.m_calibType = ECalibrateMethod::FivePointLogic;
  rqs.m_solbVect = {1.1, 1.2, 1.3, 1.4, 1.5, 0.9, -11, -8.9, 98.2};
  TcpSocket::instance().sendFrame(Instruction::CalibrationMeasure,
                                  rqs.toJson());
}

void CalibPageWgt::stateChanged(QAbstractSocket::SocketState sta) {
  if (QAbstractSocket::ConnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:green");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器已连接"));
  } else if (QAbstractSocket::UnconnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:red");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器未连接"));
  }
}

void CalibPageWgt::frameReady(Instruction instruction, QByteArray buf) {
  // ok
}

void CalibPageWgt::on_cbbCalibType_currentIndexChanged(int index) {
  auto calibType =
      (ECalibrateMethod)ui->cbbCalibType->itemData(index).value<char>();
}

void CalibPageWgt::on_btnCalcCalibCurve_clicked() {
  // calc
}

void CalibPageWgt::on_btnAddRow_clicked() {
  //+1
}

void CalibPageWgt::on_btnDelRow_clicked() {
  //-1
}
