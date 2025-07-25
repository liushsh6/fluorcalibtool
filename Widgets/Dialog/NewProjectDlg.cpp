#include "NewProjectDlg.h"

#include <QMessageBox>

#include "Database/Po/FittingPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SubItemPo.h"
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

ItemPtr NewProjectDlg::getData() {
  ItemPtr Item(new ItemPo);

  return Item;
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
