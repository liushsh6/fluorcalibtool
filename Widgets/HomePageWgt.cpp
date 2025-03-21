#include "HomePageWgt.h"
#include "ui_HomePageWgt.h"

HomePageWgt::HomePageWgt(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::HomePageWgt)
{
    ui->setupUi(this);
}

HomePageWgt::~HomePageWgt()
{
    delete ui;
}
