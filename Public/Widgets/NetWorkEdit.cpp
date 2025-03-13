#include "NetWorkEdit.h"

#include "ui_NetWorkEdit.h"

NetWorkEdit::NetWorkEdit(QWidget *parent)
    : QFrame(parent), ui(new Ui::NetWorkEdit) {
  ui->setupUi(this);
  ui->nu_sbx1->setObjectName("nu_networkSpinBox");
  ui->nu_sbx2->setObjectName("nu_networkSpinBox");
  ui->nu_sbx3->setObjectName("nu_networkSpinBox");
  ui->nu_sbx4->setObjectName("nu_networkSpinBox");

  ui->label->setObjectName("networkLabel");
  ui->label_2->setObjectName("networkLabel");
  ui->label_3->setObjectName("networkLabel");
}

NetWorkEdit::~NetWorkEdit() { delete ui; }

void NetWorkEdit::setText(const QString &val) {
  QStringList mlist = val.split(".");
  if (mlist.size() != 4) {
    ui->nu_sbx1->setValue(0);
    ui->nu_sbx2->setValue(0);
    ui->nu_sbx3->setValue(0);
    ui->nu_sbx4->setValue(0);
    return;
  }

  ui->nu_sbx1->setValue(mlist.at(0).toUInt());
  ui->nu_sbx2->setValue(mlist.at(1).toUInt());
  ui->nu_sbx3->setValue(mlist.at(2).toUInt());
  ui->nu_sbx4->setValue(mlist.at(3).toUInt());
}

QString NetWorkEdit::text() {
  return QString("%1.%2.%3.%4")
      .arg(ui->nu_sbx1->value())
      .arg(ui->nu_sbx2->value())
      .arg(ui->nu_sbx3->value())
      .arg(ui->nu_sbx4->value());
}

QString NetWorkEdit::text() const {
  return QString("%1.%2.%3.%4")
      .arg(ui->nu_sbx1->value())
      .arg(ui->nu_sbx2->value())
      .arg(ui->nu_sbx3->value())
      .arg(ui->nu_sbx4->value());
}
