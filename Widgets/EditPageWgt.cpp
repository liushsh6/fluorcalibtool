#include "EditPageWgt.h"
#include "ui_EditPageWgt.h"

EditPageWgt::EditPageWgt(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::EditPageWgt)
{
    ui->setupUi(this);
}

EditPageWgt::~EditPageWgt()
{
    delete ui;
}
