#include "CardPageWgt.h"

#include <QBuffer>
#include <QFileDialog>
#include <QMessageBox>
#include <QSerialPortInfo>
#include <cstring>

#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SubItemPo.h"
#include "Database/QrPo/QrCtrl.h"
#include "Database/jzg/JzgCtrl.h"
#include "Middle/Control/MainCtrl.h"
#include "Middle/Service/DataSrv.h"
#include "QrCode/QrCodeItem.h"
#include "QrCode/QrCodeSrv.h"
#include "ui_CardPageWgt.h"

CardPageWgt::CardPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::CardPageWgt) {
  ui->setupUi(this);
}

CardPageWgt::~CardPageWgt() { delete ui; }
