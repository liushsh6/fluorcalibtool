#include "MeasPageWgt.h"

#include "ui_MeasPageWgt.h"

MeasPageWgt::MeasPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::MeasPageWgt) {
  ui->setupUi(this);
}

MeasPageWgt::~MeasPageWgt() { delete ui; }
