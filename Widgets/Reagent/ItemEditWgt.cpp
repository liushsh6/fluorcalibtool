#include "ItemEditWgt.h"

#include <QMessageBox>

#include "Database/Po/RangePo.h"
#include "Database/Po/SubItemPo.h"
#include "MacrosLog.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/LineEditDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "ui_ItemEditWgt.h"

ItemEditWgt::ItemEditWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::ItemEditWgt) {
  ui->setupUi(this);
}

ItemEditWgt::~ItemEditWgt() { delete ui; }
