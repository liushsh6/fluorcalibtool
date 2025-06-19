#include "ItemEditWgt.h"

#include <QMessageBox>

#include "Database/Po/ItemPo.h"
#include "Database/Po/RangePo.h"
#include "MacrosLog.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/LineEditDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "ui_ItemEditWgt.h"

ItemEditWgt::ItemEditWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::ItemEditWgt) {
  ui->setupUi(this);

  QRegExp rx("^[A-Za-z0-9_-]+$");
  ui->letName->setValidator(new QRegExpValidator(rx, this));

  QRegExp rx2("^[-A-Za-z0-9_+=%*/><]+$");
  ui->letUnit->setValidator(new QRegExpValidator(rx2, this));

  //[0]
  ui->cbbCalc->addItem("C", (int)CalculateType::CT_C);

  ui->cbbCalc->addItem("T1", (int)CalculateType::CT_T1);
  ui->cbbCalc->addItem("C/T1", (int)CalculateType::CT_C_T1);
  ui->cbbCalc->addItem("T1/C", (int)CalculateType::CT_T1_C);

  ui->cbbCalc->addItem("T2", (int)CalculateType::CT_T2);
  ui->cbbCalc->addItem("C/T2", (int)CalculateType::CT_C_T2);
  ui->cbbCalc->addItem("T1/T2", (int)CalculateType::CT_T1_T2);
  ui->cbbCalc->addItem("T2/C", (int)CalculateType::CT_T2_C);
  ui->cbbCalc->addItem("T2/T1", (int)CalculateType::CT_T2_T1);

  ui->cbbCalc->addItem("T3", (int)CalculateType::CT_T3);
  ui->cbbCalc->addItem("C/T3", (int)CalculateType::CT_C_T3);
  ui->cbbCalc->addItem("T1/T3", (int)CalculateType::CT_T1_T3);
  ui->cbbCalc->addItem("T2/T3", (int)CalculateType::CT_T2_T3);
  ui->cbbCalc->addItem("T3/C", (int)CalculateType::CT_T3_C);
  ui->cbbCalc->addItem("T3/T1", (int)CalculateType::CT_T3_T1);
  ui->cbbCalc->addItem("T3/T2", (int)CalculateType::CT_T3_T2);

  //[2]
  m_rangeModel = new QStandardItemModel(6, 3, this);
  m_rangeModel->setHeaderData(0, Qt::Horizontal, tr("最小值"));
  m_rangeModel->setHeaderData(1, Qt::Horizontal, tr("最大值"));
  m_rangeModel->setHeaderData(2, Qt::Horizontal, tr("标签"));
  ui->tableVRange->setModel(m_rangeModel);

  ui->tableVRange->setItemDelegateForColumn(0, new DoubleSpinBoxDelegate());
  ui->tableVRange->setItemDelegateForColumn(1, new DoubleSpinBoxDelegate());
  ui->tableVRange->setItemDelegateForColumn(
      2, new LineEditDelegate("^[-A-Za-z0-9_+=*/><]+$"));
  ui->tableVRange->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  // 值改变
  connect(ui->letName, &QLineEdit::textChanged, this,
          &ItemEditWgt::valueChangeSlot);
  connect(ui->letUnit, &QLineEdit::textChanged, this,
          &ItemEditWgt::valueChangeSlot);
  connect(ui->cbbDecimal, QOverload<int>::of(&QComboBox::currentIndexChanged),
          this, &ItemEditWgt::valueChangeSlot);
  connect(ui->cbbCalc, QOverload<int>::of(&QComboBox::currentIndexChanged),
          this, &ItemEditWgt::valueChangeSlot);
  connect(ui->dsbxLineMin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
          this, &ItemEditWgt::valueChangeSlot);
  connect(ui->dsbxLineMax, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
          this, &ItemEditWgt::valueChangeSlot);
  connect(m_rangeModel, &QStandardItemModel::dataChanged, this,
          &ItemEditWgt::valueChangeSlot);
  connect(ui->btnAdd, &QPushButton::clicked, this,
          &ItemEditWgt::valueChangeSlot);
  connect(ui->btnMinus, &QPushButton::clicked, this,
          &ItemEditWgt::valueChangeSlot);
}

ItemEditWgt::~ItemEditWgt() { delete ui; }

void ItemEditWgt::setItemPtr(ItemPtr itemPtr) {
  m_itemPtr = itemPtr;

  // const auto igPtr = DataSrv::instance().itemGroup();
  // for (int i = 0; i < igPtr->m_peakValuePtrVect.size(); i++) {
  //   auto peakPtr = igPtr->m_peakValuePtrVect.at(i);
  //   if (peakPtr->m_peakType == PeakType::PT_C && !peakPtr->m_isDelete) {
  //   }
  // }
  ui->letName->setText(itemPtr->m_name);
  ui->letUnit->setText(itemPtr->m_unit);

  // auto cbbIdx = ui->cbbCalibType->findData((char)itemPtr->m_calibMethon);
  // ui->cbbCalibType->setCurrentIndex(cbbIdx);
  ui->cbbDecimal->setCurrentIndex(itemPtr->m_decimal);
  ui->cbbCalc->setCurrentIndex((int)itemPtr->m_calcType);
  ui->dsbxLineMin->setValue(itemPtr->m_lineMin);
  ui->dsbxLineMax->setValue(itemPtr->m_lineMax);

  int i = 0;
  for (const auto &rangePo : itemPtr->m_rangePtrVect) {
    ui->tableVRange->setRowHidden(i, rangePo->m_isDelete);
    m_rangeModel->setData(m_rangeModel->index(i, 0), rangePo->m_minValue);
    m_rangeModel->setData(m_rangeModel->index(i, 1), rangePo->m_maxValue);
    m_rangeModel->setData(m_rangeModel->index(i, 2), rangePo->m_label);
    i++;
  }
}

bool ItemEditWgt::saveItem() {
  if (ui->letName->text().trimmed() == "") {
    QMessageBox::warning(this, tr("警告"), tr("名称不能为空"));
    return false;
  }

  m_itemPtr->m_name = ui->letName->text();
  m_itemPtr->m_unit = ui->letUnit->text();
  // m_itemPtr->m_calibMethon =
  //     (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();
  m_itemPtr->m_decimal = ui->cbbDecimal->currentIndex();
  m_itemPtr->m_calcType = (CalculateType)ui->cbbCalc->currentData().toInt();
  m_itemPtr->m_lineMin = ui->dsbxLineMin->value();
  m_itemPtr->m_lineMax = ui->dsbxLineMax->value();

  for (int i = 0; i < m_itemPtr->m_rangePtrVect.size(); i++) {
    auto rangePtr = m_itemPtr->m_rangePtrVect.at(i);
    rangePtr->m_minValue =
        m_rangeModel->data(m_rangeModel->index(i, 0)).toDouble();
    rangePtr->m_maxValue =
        m_rangeModel->data(m_rangeModel->index(i, 1)).toDouble();
    rangePtr->m_label =
        m_rangeModel->data(m_rangeModel->index(i, 2)).toString();
    rangePtr->m_isDelete = ui->tableVRange->isRowHidden(i);
  }

  return true;
}

void ItemEditWgt::setLineRange(double min, double max) {
  ui->dsbxLineMin->setValue(min);
  ui->dsbxLineMax->setValue(max);
}

void ItemEditWgt::getLineRange(double &min, double &max) {
  min = ui->dsbxLineMin->value();
  max = ui->dsbxLineMax->value();
}

void ItemEditWgt::on_btnAdd_clicked() {
  for (int i = 0; i < m_rangeModel->rowCount(); i++) {
    if (ui->tableVRange->isRowHidden(i)) {
      ui->tableVRange->setRowHidden(i, false);
      break;
    }
  }
}

void ItemEditWgt::on_btnMinus_clicked() {
  for (int i = 5; i > 0; i--) {
    if (!ui->tableVRange->isRowHidden(i)) {
      ui->tableVRange->setRowHidden(i, true);
      break;
    }
  }
}

void ItemEditWgt::on_cbbDecimal_currentIndexChanged(int index) {
  ui->dsbxLineMin->setDecimals(index);
  ui->dsbxLineMax->setDecimals(index);

  auto delegate = ui->tableVRange->itemDelegateForColumn(0);
  auto sbx = static_cast<DoubleSpinBoxDelegate *>(delegate);
  if (sbx) sbx->setDecimals(index);

  delegate = ui->tableVRange->itemDelegateForColumn(1);
  sbx = static_cast<DoubleSpinBoxDelegate *>(delegate);
  if (sbx) sbx->setDecimals(index);

  emit decimalsChange(index);
}

void ItemEditWgt::on_cbbCalc_currentIndexChanged(int index) {
  emit calculateTypeChange((CalculateType)ui->cbbCalc->itemData(index).toInt());
}

void ItemEditWgt::valueChangeSlot() { emit valueChange(); }
