#include "CalibPageWgt.h"
#include "ui_CalibPageWgt.h"

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CalibPageWgt)
{
    ui->setupUi(this);
}

CalibPageWgt::~CalibPageWgt()
{
    delete ui;
}
