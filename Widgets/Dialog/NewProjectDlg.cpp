#include "NewProjectDlg.h"

#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampPo.h"
#include "MacrosLog.h"
#include "ui_NewProjectDlg.h"

NewProjectDlg::NewProjectDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::NewProjectDlg) {
  ui->setupUi(this);

  ui->detExpire->setDate(QDate::currentDate());

  connect(ui->buttonBox, &QDialogButtonBox::accepted, this,
          &NewProjectDlg::accept);
  connect(ui->buttonBox, &QDialogButtonBox::rejected, this,
          &NewProjectDlg::reject);
}

NewProjectDlg::~NewProjectDlg() { delete ui; }

ItemGroupPtr NewProjectDlg::getData() {
  ItemGroupPtr itemGroup(new ItemGroupPo);
  itemGroup->m_deviceType = ItemGroupPo::DT_Fluor;
  itemGroup->m_batchNumber = ui->letBatch->text();
  itemGroup->m_serialNumber = ui->sbxSerial->value();
  itemGroup->m_expiration = ui->detExpire->date();
  itemGroup->m_code = ui->letCode->text();
  itemGroup->m_name = ui->letName->text();
  itemGroup->m_collectingPoints = ui->sbxColle->value();
  // itemGroup->m_sampleList = "0|1|2";
  // itemGroup->m_calibMethon = ECalibrateMethod::FivePointLogic;

  for (int i = 0; i < 3; i++) {
    SampTypePtr sampTypePtr(new SampTypePo);
    // sampTypePtr->m_sampIndex = i;
    sampTypePtr->m_sampType = SampTypePo::SampType(i);
    sampTypePtr->m_itemGroupPtr = itemGroup;
    sampTypePtr->m_isDelete = false;
    itemGroup->m_sampTypePtrVect << sampTypePtr;
  }

  //[0]
  for (int i = 0; i < 3; i++) {
    ItemPtr item(new ItemPo);
    item->m_name = QString("T%1").arg(i + 1);
    item->m_itemType = static_cast<ItemPo::ItemType>(i);
    // item->m_calibMethon = ECalibrateMethod::FourPointLogic;
    item->m_lineMin = 0;
    item->m_lineMax = 100;
    item->m_decimal = 2;
    item->m_calcType = ItemPo::CT_C;
    item->m_isDelete = (i != 0);
    item->m_itemGroupPtr = itemGroup;

    for (int j = 0; j < 6; j++) {
      RangePtr range(new RangePo);
      range->m_minValue = 0;
      range->m_maxValue = 10;
      range->m_itemPtr = item;
      range->m_isDelete = (j != 0);
      item->m_rangePtrVect << range;
    }

    for (int j = 0; j < 3; j++) {
      auto sampTypePtr = itemGroup->m_sampTypePtrVect[j];

      SampPtr samp(new SampPo);
      samp->m_sampTypePtr = sampTypePtr;
      samp->m_calibMethon = ECalibrateMethod::FivePointLogic;
      samp->m_itemPtr = item;
      samp->setCalibData({0, 0, 0, 0, 0}, {0, 0, 0, 0, 0});
      // samp->m_calibDataBlob = buf;
      // LOG_DEBUG << "okk:" << buf.toHex();

      item->m_sampPtrVect << samp;
      sampTypePtr->m_sampPtrVect << samp;
    }

    itemGroup->m_itemPtrVect << item;
  }

  //[1]
  for (int i = 0; i < 4; i++) {
    PeakValuePtr peak(new PeakValuePo);
    peak->m_peakType = static_cast<PeakValuePo::PeakType>(i);
    peak->m_startPos = 0;
    // peak->m_defauPos = 50;
    peak->m_endPos = 100;
    peak->m_number = 20;
    peak->m_isDelete = (i != 1);
    peak->m_itemGroupPtr = itemGroup;

    itemGroup->m_peakValuePtrVect << peak;
  }

  return itemGroup;
}
