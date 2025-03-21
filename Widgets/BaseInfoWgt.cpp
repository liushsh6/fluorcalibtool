#include "BaseInfoWgt.h"
#include "ui_BaseInfoWgt.h"

BaseInfoWgt::BaseInfoWgt(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::BaseInfoWgt)
{
    ui->setupUi(this);
}

BaseInfoWgt::~BaseInfoWgt()
{
    delete ui;
}
