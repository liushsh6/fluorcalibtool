#include "InstrConnDlg.h"

#include "Public/NetWork/TcpSocket.h"
#include "Settings/AppConfig.h"
#include "Settings/SysCfg.h"
#include "ui_InstrConnDlg.h"

InstrConnDlg::InstrConnDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::InstrConnDlg) {
  ui->setupUi(this);

  connect(&TcpSocket::instance(),
          SIGNAL(stateChanged(QAbstractSocket::SocketState)), this,
          SLOT(stateChanged(QAbstractSocket::SocketState)));
  connect(&TcpSocket::instance(), &TcpSocket::errorOccurred, this,
          &InstrConnDlg::errorOccurred);
}

InstrConnDlg::~InstrConnDlg() { delete ui; }

void InstrConnDlg::showEvent(QShowEvent *e) {
  ui->ip->setText(cfg::App::instance().read<SysCfg>().m_ipAddress);

  if (TcpSocket::instance().isConnection()) {
    ui->lblNetSta->setStyleSheet("background-color:green;border-radius:4px;");
    ui->lblNetSta->setText(tr("仪器已连接"));
  } else {
    ui->lblNetSta->setStyleSheet("background-color:red;border-radius:4px;");
    ui->lblNetSta->setText(tr("仪器未连接"));
  }

  QDialog::showEvent(e);
}

void InstrConnDlg::hideEvent(QHideEvent *) {
  SysCfg cfg = cfg::App::instance().read<SysCfg>();
  cfg.m_ipAddress = ui->ip->text();
  cfg::App::instance().write(cfg);
}

void InstrConnDlg::stateChanged(QAbstractSocket::SocketState sta) {
  LOG_DEBUG << sta;
  if (QAbstractSocket::ConnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:green;border-radius:4px;");
    ui->lblNetSta->setText(tr("仪器已连接"));
  } else if (QAbstractSocket::UnconnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:red;border-radius:4px;");
    ui->lblNetSta->setText(tr("仪器未连接"));
  }
}

void InstrConnDlg::errorOccurred(QAbstractSocket::SocketError err) {
  LOG_DEBUG << err;
  // if (QAbstractSocket::SocketError == err) {
  //   ui->lblNetSta->setStyleSheet("background-color:red");
  //   ui->lblNetSta->setText(tr("仪器未连接"));
  // }
}

void InstrConnDlg::on_btnOpen_clicked() {
  TcpSocket::instance().connectToHost(ui->ip->text());
}

void InstrConnDlg::on_btnClose_clicked() { TcpSocket::instance().close(); }
