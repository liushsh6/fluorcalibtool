#include "InstrConnDlg.h"

#include "Public/Common/Socket.h"
#include "ui_InstrConnDlg.h"

InstrConnDlg::InstrConnDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::InstrConnDlg) {
  ui->setupUi(this);

  ui->ip->setText("192.168.3.240");

  // m_socket = new QTcpSocket(this);
}

InstrConnDlg::~InstrConnDlg() { delete ui; }

void InstrConnDlg::on_btnConnect_clicked() {
  Socket::instance().connectToHost(ui->ip->text(), 10087);

  Socket::instance().write(Continuous_Measurement, "600");
}
