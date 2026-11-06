#include "NewItemDlg.h"

#include <QMessageBox>

#include "database/item/ItemValidation.h"
#include "database/store/ItemRepository.h"
#include "ui_NewItemDlg.h"
#include <QRegularExpressionValidator>

NewItemDlg::NewItemDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::NewItemDlg) {
  ui->setupUi(this);

  QRegularExpression re(QStringLiteral("^[A-Za-z0-9_-]+$"),
                        QRegularExpression::UseUnicodePropertiesOption);
  QRegularExpression re_with_cn(QStringLiteral("^[\\p{L}\\p{N}_-]+$"),
                                QRegularExpression::UseUnicodePropertiesOption);
  ui->letBatch->setValidator(new QRegularExpressionValidator(re, this));
  ui->letCode->setValidator(new QRegularExpressionValidator(re, this));
  ui->letName->setValidator(new QRegularExpressionValidator(re_with_cn, this));

  ui->detExpire->setDate(QDate::currentDate().addYears(2));
  ui->letBatch->setText(QDate::currentDate().toString("yyyyMMdd"));
}

NewItemDlg::~NewItemDlg() { delete ui; }

void NewItemDlg::setFixedCollectingPoints(int pointCount) {
  ui->sbxColle->setValue(pointCount);
  ui->sbxColle->setReadOnly(true);
  ui->sbxColle->setToolTip(tr("沿用调试页的采样点数"));
}

ItemPo NewItemDlg::document(int subItemCount) const {
  auto result = makeDefaultItemPo();
  result.deviceType = ui->cbbDevType->currentIndex();
  result.batchNumber = ui->letBatch->text().trimmed();
  result.expiration = ui->detExpire->date();
  result.code = ui->letCode->text().trimmed();
  result.name = ui->letName->text().trimmed();
  result.collectingPoints = ui->sbxColle->value();
  result.serialNumber = 1;
  TemporaryIdAllocator ids(result);
  while (result.subItems.size() < qBound(1, subItemCount, kMaxSubItems)) {
    SubItemPo sub{ids.next()};
    sub.name = QString("Item%1").arg(result.subItems.size() + 1);
    result.subItems.append(sub);
  }
  return result;
}

void NewItemDlg::on_btnOk_clicked() {
  const auto candidate = document();
  const auto validation = validateItem(candidate);
  if (!validation) {
    QMessageBox::warning(this, tr("警告"), validation.message());
    return;
  }
  if (candidate.batchNumber.isEmpty() || candidate.code.isEmpty() ||
      candidate.name.isEmpty()) {
    QMessageBox::warning(this, tr("警告"), tr("存在空字段"));
    return;
  }
  QString error;
  const bool duplicate = ItemRepository::instance().exists(
      candidate.code, candidate.name, candidate.batchNumber, 0, &error);
  if (!error.isEmpty() || duplicate) {
    QMessageBox::warning(this, tr("提示"),
                         error.isEmpty() ? tr("项目已存在！") : error);
    return;
  }
  accept();
}

void NewItemDlg::on_btnCancel_clicked() { reject(); }
