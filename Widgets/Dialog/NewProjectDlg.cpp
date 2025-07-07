#include "NewProjectDlg.h"

#include <QMessageBox>

#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampPo.h"
#include "MacrosLog.h"
#include "ui_NewProjectDlg.h"

#define MAX_SAMP_TYPE 5
#define MAX_PEAK 4
#define MAX_RANGE 6
#define MAX_ITEM 3

NewProjectDlg::NewProjectDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::NewProjectDlg) {
  ui->setupUi(this);

  QRegExp rx("^[A-Za-z0-9_-]+$");
  ui->letBatch->setValidator(new QRegExpValidator(rx, this));
  ui->letCode->setValidator(new QRegExpValidator(rx, this));
  ui->letName->setValidator(new QRegExpValidator(rx, this));

  ui->detExpire->setDate(QDate::currentDate().addYears(2));
  ui->letBatch->setText(QDate::currentDate().toString("yyyyMMdd"));
}

NewProjectDlg::~NewProjectDlg() { delete ui; }

ItemGroupPtr NewProjectDlg::getData() {
  ItemGroupPtr itemGroup(new ItemGroupPo);

  itemGroup->m_id = -1;
  itemGroup->m_deviceType = DeviceType::DT_Fluor;
  itemGroup->m_batchNumber = ui->letBatch->text();
  itemGroup->m_serialNumber = ui->sbxSerial->value();
  itemGroup->m_expiration = ui->detExpire->date();
  itemGroup->m_code = ui->letCode->text();
  itemGroup->m_name = ui->letName->text();
  itemGroup->m_collectingPoints = ui->sbxColle->value();

  for (int i = 0; i < MAX_SAMP_TYPE; i++) {
    SampTypePtr sampTypePtr(new SampTypePo);

    sampTypePtr->m_id = -1;
    // sampTypePtr->m_sampIndex = i;
    sampTypePtr->m_sampType = SampType(i);
    sampTypePtr->m_itemGroupPtr = itemGroup;
    sampTypePtr->m_isDelete = (i != 0);
    itemGroup->m_sampTypePtrVect << sampTypePtr;
  }

  //[0]
  for (int i = 0; i < MAX_ITEM; i++) {
    ItemPtr item(new ItemPo);

    item->m_id = -1;
    item->m_name = QString("T%1").arg(i + 1);
    item->m_itemType = static_cast<ItemType>(i);
    item->m_lineMin = 0;
    item->m_lineMax = 100;
    item->m_decimal = 2;
    item->m_calcType = CalculateType::CT_C;
    item->m_isDelete = (i != 0);
    item->m_itemGroupPtr = itemGroup;

    for (int j = 0; j < MAX_RANGE; j++) {
      RangePtr range(new RangePo);

      range->m_id = -1;
      range->m_minValue = i * 10;
      range->m_maxValue = range->m_minValue + 10;
      range->m_label = "" /*QString("%1").arg(j)*/;
      range->m_itemPtr = item;
      range->m_isDelete = (j != 0);
      item->m_rangePtrVect << range;
    }

    for (int j = 0; j < MAX_SAMP_TYPE; j++) {
      auto sampTypePtr = itemGroup->m_sampTypePtrVect[j];

      SampPtr samp(new SampPo);
      samp->m_id = -1;
      samp->m_sampTypePtr = sampTypePtr;
      samp->m_calibMethon = ECalibrateMethod::FivePointLogic;
      samp->m_itemPtr = item;
      samp->setCalibData({0, 0, 0, 0, 0}, {0, 0, 0, 0, 0});

      item->m_sampPtrVect << samp;
      sampTypePtr->m_sampPtrVect << samp;
    }

    itemGroup->m_itemPtrVect << item;
  }

  //[1]
  for (int i = 0; i < MAX_PEAK; i++) {
    PeakValuePtr peak(new PeakValuePo);

    peak->m_id = -1;
    peak->m_peakType = static_cast<PeakType>(i);
    peak->m_startPos = 0;
    peak->m_endPos = 100;
    peak->m_number = 20;
    peak->m_isDelete = (i != 1);
    peak->m_itemGroupPtr = itemGroup;

    itemGroup->m_peakValuePtrVect << peak;
  }

  return itemGroup;
}

void NewProjectDlg::on_btnOk_clicked() {
  if (ui->letBatch->text().trimmed() == "" ||
      ui->letCode->text().trimmed() == "" ||
      ui->letName->text().trimmed() == "") {
    QMessageBox::warning(this, tr("警告"), tr("存在空字段"));
    return;
  }
  accept();
}

void NewProjectDlg::on_btnCancel_clicked() { reject(); }
