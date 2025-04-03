#include "CalibPageWgt.h"

#include "Common/GlobalEnum.h"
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

void CalibPageWgt::createSocket() {
  ui->lblNetSta->setStyleSheet("background-color:red");
  connect(&TcpSocket::instance(), &TcpSocket::stateChanged, this,
          &CalibPageWgt::stateChanged);
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &CalibPageWgt::frameReady);
}

void CalibPageWgt::createDataGui() {
  // [1]
  m_rangeModelT1 = new QStandardItemModel(1, 3, this);
  m_rangeModelT2 = new QStandardItemModel(1, 3, this);
  m_rangeModelT3 = new QStandardItemModel(1, 3, this);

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

  m_calibModel = new QStandardItemModel(1, 6, this);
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
