#include "CalibPageWgt.h"

#include "Common/GlobalEnum.h"
#include "NetWork/Protocol/CalibMeas.h"
#include "Public/NetWork/TcpSocket.h"
#include "ui_CalibPageWgt.h"

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);

  ui->splitter->setSizes({250, 1000});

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

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::on_btnStartMeasure_clicked() {}

void CalibPageWgt::on_pushButton_clicked() {
  CalibMeasRqs rqs;
  rqs.m_calibType = ECalibrateMethod::FivePointLogic;
  rqs.m_solbVect = {1.1, 1.2, 1.3, 1.4, 1.5, 0.9, -11, -8.9, 98.2};
  TcpSocket::instance().sendFrame(Instruction::CalibrationMeasure,
                                  rqs.toJson());
}
