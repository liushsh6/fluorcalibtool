#include "CalibPageWgt.h"

#include "ui_CalibPageWgt.h"

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);

  ui->splitter->setSizes({250, 1000});
}

CalibPageWgt::~CalibPageWgt() { delete ui; }
