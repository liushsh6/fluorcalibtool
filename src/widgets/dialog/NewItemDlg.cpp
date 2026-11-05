#include "NewItemDlg.h"

#include <QMessageBox>

#include "database/po/FittingPo.h"
#include "database/po/PeakPo.h"
#include "database/po/RangePo.h"
#include "database/po/RangeProfilePo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "MacrosLog.h"
#include "ui_NewItemDlg.h"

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

ItemPtr NewItemDlg::getData(int subItemCount) {
  // 创建项目
  ItemPtr itemPtr(new ItemPo);
  itemPtr->m_id = -1;
  itemPtr->m_deviceType = DeviceType(ui->cbbDevType->currentIndex());
  itemPtr->m_batchNumber = ui->letBatch->text();
  itemPtr->m_expiration = ui->detExpire->date();
  itemPtr->m_code = ui->letCode->text();
  itemPtr->m_name = ui->letName->text();
  itemPtr->m_collectingPoints = ui->sbxColle->value();
  itemPtr->m_serialNumber = 1;

  for (int i = 0; i < 1; i++) {
    SampTypePtr sampTypePtr(new SampTypePo);
    sampTypePtr->m_id = -1;
    sampTypePtr->m_sampType = SampType(i);
    sampTypePtr->m_itemPtr = itemPtr;
    itemPtr->m_sampTypePtrVect << sampTypePtr;
  }

  for (int i = 0; i < qBound(1, subItemCount, kMaxSubItems); i++) {
    SubItemPtr subPtr(new SubItemPo);
    subPtr->m_id = -1;
    subPtr->m_name = QString("Item%1").arg(i + 1);
    subPtr->m_sortOrder = static_cast<quint32>(i);
    // subPtr->m_itemType = static_cast<ItemType>(i);
    subPtr->m_itemPtr = itemPtr;

    itemPtr->m_subItemPtrVect << subPtr;
  }

  // Create one reusable reference profile, not separate ranges per target.
  auto profile = QSharedPointer<RangeProfilePo>::create();
  profile->m_id = -1;
  profile->m_name = tr("默认参考范围");
  profile->m_itemPtr = itemPtr;
  // Historical defaults: six [min, max] rows in ten-unit increments.
  // The first row is normal; users can adjust every row in the range editor.
  for (int i = 0; i < 6; ++i) {
    auto range = QSharedPointer<RangePo>::create();
    range->m_id = -1;
    range->m_minValue = static_cast<float>(i * 10);
    range->m_maxValue = static_cast<float>((i + 1) * 10);
    range->m_isNormal = (i == 0);
    range->m_sortOrder = static_cast<quint32>(i);
    range->m_rangeProfilePtr = profile;
    profile->m_rangePtrVect.append(range);
  }
  itemPtr->m_rangeProfilePtrVect.append(profile);

  for (int i = 0; i < 2; i++) {
    PeakPtr peak(new PeakPo);
    peak->m_id = -1;
    peak->m_peakType = static_cast<PeakType>(i);
    peak->m_startPos = 0;
    peak->m_endPos = 100;
    peak->m_number = 20;
    peak->m_itemPtr = itemPtr;

    itemPtr->m_peakPtrVect << peak;
  }

  return itemPtr;
}

void NewItemDlg::on_btnOk_clicked() {
  if (ui->letBatch->text().trimmed() == "" ||
      ui->letCode->text().trimmed() == "" ||
      ui->letName->text().trimmed() == "") {
    QMessageBox::warning(this, tr("警告"), tr("存在空字段"));
    return;
  }

  // 检测项目是否存在
  qx_query query;
  query.where("t_item.batch_number")
      .isEqualTo(ui->letBatch->text())
      .and_OpenParenthesis("t_item.code")
      .isEqualTo(ui->letCode->text())
      .or_("t_item.name")
      .isEqualTo(ui->letName->text())
      .closeParenthesis();
  if (qx::dao::count<ItemPo>(query)) {
    QMessageBox::warning(this, tr("提示"), tr("项目已存在！！"));
    return;
  }

  accept();
}

void NewItemDlg::on_btnCancel_clicked() { reject(); }
