#include "InstrConnDlg.h"

#include "Public/Common/Socket.h"
#include "ui_InstrConnDlg.h"

InstrConnDlg::InstrConnDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::InstrConnDlg) {
  ui->setupUi(this);

  ui->ip->setText("192.168.3.55");
  ui->lblNetSta->setStyleSheet("background-color:red");

  connect(&Socket::instance(),
          SIGNAL(stateChanged(QAbstractSocket::SocketState)), this,
          SLOT(stateChanged(QAbstractSocket::SocketState)));
  connect(&Socket::instance(), &Socket::errorOccurred, this,
          &InstrConnDlg::errorOccurred);
}

InstrConnDlg::~InstrConnDlg() { delete ui; }

void InstrConnDlg::stateChanged(QAbstractSocket::SocketState sta) {
  LOG_DEBUG << sta;
  if (QAbstractSocket::ConnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:green");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器已连接"));
  }
}

void InstrConnDlg::errorOccurred(QAbstractSocket::SocketError err) {
  LOG_DEBUG << err;
  // if (QAbstractSocket::SocketError == err) {
  //   ui->lblNetSta->setStyleSheet("background-color:red");
  //   ui->lblNetSta->setText(QString::fromLocal8Bit("仪器未连接"));
  // }
}

void InstrConnDlg::on_btnConnect_clicked() {
  Socket::instance().connectToHost(ui->ip->text(), 10087);
}

void InstrConnDlg::on_btnTest_clicked() {
  Socket::instance().write(Test, "test");
}
