#include "DebugPageWgt.h"
#include "ui_DebugPageWgt.h"

DebugPageWgt::DebugPageWgt(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::DebugPageWgt)
{
    ui->setupUi(this);
}

DebugPageWgt::~DebugPageWgt()
{
    delete ui;
}
