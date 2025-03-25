#include "ItemWgt.h"
#include "ui_ItemWgt.h"

ItemWgt::ItemWgt(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::ItemWgt)
{
    ui->setupUi(this);
}

ItemWgt::~ItemWgt()
{
    delete ui;
}
