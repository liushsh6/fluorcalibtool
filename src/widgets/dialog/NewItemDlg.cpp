#include "NewItemDlg.h"

#include <QMessageBox>

#include "database/item/ItemValidation.h"
#include "database/store/ItemRepository.h"
#include "ui_NewItemDlg.h"
#include <QRegularExpressionValidator>

NewItemDlg::NewItemDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::NewItemDlg) {
  ui->setupUi(this);
  ui->lblGuide->hide();

  QRegularExpression re(QStringLiteral("^[A-Za-z0-9_-]+$"),
                        QRegularExpression::UseUnicodePropertiesOption);
  QRegularExpression re_with_cn(QStringLiteral("^[\\p{L}\\p{N}_/-]+$"),
                                QRegularExpression::UseUnicodePropertiesOption);
  ui->letBatch->setValidator(new QRegularExpressionValidator(re, this));
  ui->letCode->setValidator(new QRegularExpressionValidator(re, this));
  // ui->letName->setValidator(new QRegularExpressionValidator(re_with_cn, this));

  QRegularExpression re_with_cn_empty(
      QStringLiteral("^[\\p{L}\\p{N}_/-](?:[\\p{L}\\p{N}_/"
                     "\\x{0020}\\x{3000}-]*[\\p{L}\\p{N}_/-])?$"),
      QRegularExpression::UseUnicodePropertiesOption);
  ui->letName->setValidator(
      new QRegularExpressionValidator(re_with_cn_empty, this));

  ui->detExpire->setDate(QDate::currentDate().addYears(2));
  ui->letBatch->setText(QDate::currentDate().toString("yyyyMMdd"));
}

NewItemDlg::~NewItemDlg() { delete ui; }

void NewItemDlg::setGuideText(const QString &text) {
  ui->lblGuide->setText(text);
  ui->lblGuide->setVisible(!text.isEmpty());
}

void NewItemDlg::setImportedItem(const ItemPo &item) {
  m_imported = item;
  setWindowTitle(tr("另存试剂"));
  ui->letBatch->setMaxLength(
      qMax(ui->letBatch->maxLength(), item.batchNumber.size()));
  ui->letName->setMaxLength(qMax(ui->letName->maxLength(), item.name.size()));
  ui->letCode->setMaxLength(qMax(ui->letCode->maxLength(), item.code.size()));
  ui->letBatch->setText(item.batchNumber);
  ui->letName->setText(item.name);
  ui->letCode->setText(item.code);

  // Keep imported algorithm settings and metadata other than these three fields.
  ui->cbbDevType->setCurrentIndex(int(item.deviceType));
  ui->detExpire->setDate(item.expiration);
  ui->sbxColle->setMaximum(
      qMax(ui->sbxColle->maximum(), int(item.collectingPoints)));
  ui->sbxColle->setValue(int(item.collectingPoints));
  ui->cbbDevType->setEnabled(false);
  ui->detExpire->setEnabled(false);
  ui->sbxColle->setEnabled(false);
}

void NewItemDlg::setFixedCollectingPoints(int pointCount) {
  ui->sbxColle->setValue(pointCount);
  ui->sbxColle->setReadOnly(true);
  ui->sbxColle->setToolTip(tr("沿用调试页的采样点数"));
}

ItemPo NewItemDlg::document(int subItemCount) const {
  auto result = m_imported ? *m_imported : makeDefaultItemPo();
  if (!m_imported)
    result.deviceType = ui->cbbDevType->currentIndex();
  result.batchNumber = ui->letBatch->text().trimmed();
  result.code = ui->letCode->text().trimmed();
  result.name = ui->letName->text().trimmed();
  if (!m_imported) {
    result.expiration = ui->detExpire->date();
    result.collectingPoints = ui->sbxColle->value();
    result.serialNumber = 1;
    TemporaryIdAllocator ids(result);
    while (result.subItems.size() < qBound(1, subItemCount, kMaxSubItems)) {
      SubItemPo sub{ids.next()};
      sub.name = QString("Item%1").arg(result.subItems.size() + 1);
      result.subItems.append(sub);
    }
  }
  return result;
}

void NewItemDlg::on_btnOk_clicked() {
  const auto candidate = document();
  const auto validation = validateProjectMetadata(candidate);
  if (!validation) {
    QMessageBox::warning(this, tr("试剂信息无效"), validation.userMessage());
    const auto path = validation.errors.first().path;
    QWidget *editor =
        path == "name"          ? static_cast<QWidget *>(ui->letName)
        : path == "code"        ? static_cast<QWidget *>(ui->letCode)
        : path == "batchNumber" ? static_cast<QWidget *>(ui->letBatch)
        : path == "expiration"  ? static_cast<QWidget *>(ui->detExpire)
        : path == "deviceType"  ? static_cast<QWidget *>(ui->cbbDevType)
                                : static_cast<QWidget *>(ui->sbxColle);
    editor->setFocus(Qt::OtherFocusReason);
    if (auto *line = qobject_cast<QLineEdit *>(editor))
      line->selectAll();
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
