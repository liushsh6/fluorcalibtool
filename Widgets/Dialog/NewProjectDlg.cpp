#include "NewProjectDlg.h"

#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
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

  ItemPtr item1(new ItemPo);
  item1->m_lineMin = 0;
  item1->m_lineMax = 100;
  item1->m_decimal = 2;
  item1->m_calcType = ItemPo::CT_X1;
  item1->m_calibMethon = ItemPo::OnePointLinear;
  item1->m_itemGroupPtr = itemGroup;

  PeakValuePtr peak(new PeakValuePo);
  peak->m_peakType = PeakValuePo::PT_T1;
  peak->m_startPos = 0;
  peak->m_defauPos = 50;
  peak->m_endPos = 100;
  peak->m_number = 20;
  peak->m_itemGroupPtr = itemGroup;

  itemGroup->m_itemPtrVect << item1;
  itemGroup->m_peakValuePtrVect << peak;

  return itemGroup;
}
