#include "CardPageWgt.h"
#include "ui_CardPageWgt.h"

CardPageWgt::CardPageWgt(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CardPageWgt)
{
    ui->setupUi(this);
}

CardPageWgt::~CardPageWgt()
{
    delete ui;
}
