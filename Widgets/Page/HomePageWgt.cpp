#include "HomePageWgt.h"

#include <QDateTime>
#include <QMessageBox>

#include "Database/Po/SubItemPo.h"
#include "Database/Po/PeakPo.h"
#include "Middle/Control/MainCtrl.h"
#include "Middle/Delegate/EnumDelegate.h"
#include "Middle/Delegate/LineEditDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "Widgets/Dialog/LoginDlg.h"
#include "Widgets/Dialog/NewProjectDlg.h"
#include "ui_HomePageWgt.h"

HomePageWgt::HomePageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::HomePageWgt) {
  ui->setupUi(this);
}

HomePageWgt::~HomePageWgt() { delete ui; }
