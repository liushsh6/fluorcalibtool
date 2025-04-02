#include "CardPageWgt.h"

#include "ui_CardPageWgt.h"

CardPageWgt::CardPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::CardPageWgt) {
  ui->setupUi(this);

  ui->lblCode->setPixmap(QPixmap(":/Res/csszxsw.png").scaled(300, 300));
}

CardPageWgt::~CardPageWgt() { delete ui; }
