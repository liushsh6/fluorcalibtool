#include "ItemEditWgt.h"

#include <QMessageBox>

#include "Database/Po/RangePo.h"
#include "Database/Po/SubItemPo.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/LineEditDelegate.h"
#include "ui_ItemEditWgt.h"

ItemEditWgt::ItemEditWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::ItemEditWgt) {
  ui->setupUi(this);

  initUi();
  initRangeTable();
  createLiveBindings();
}

ItemEditWgt::~ItemEditWgt() { delete ui; }

void ItemEditWgt::initRangeTable() {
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
}

void ItemEditWgt::loadRangeModel() {
  if (!m_ptr) return;

  m_rangeModel->blockSignals(true);
  m_rangeModel->removeRows(0, m_rangeModel->rowCount());

  // :contentReference[oaicite:2]{index=2}
  const auto &vect = m_ptr->m_rangePtrVect;
  for (int r = 0; r < vect.size(); ++r) {
    const auto &rp = vect.at(r);
    QList<QStandardItem *> rowItems;

    // :contentReference[oaicite:3]{index=3}
    auto *itMin = new QStandardItem(QString::number(rp->m_minValue));
    auto *itMax = new QStandardItem(QString::number(rp->m_maxValue));
    auto *itLabel = new QStandardItem(rp->m_label);

    itMin->setData(r, Qt::UserRole);
    itMax->setData(r, Qt::UserRole);
    itLabel->setData(r, Qt::UserRole);

    rowItems << itMin << itMax << itLabel;
    m_rangeModel->appendRow(rowItems);
  }
  m_rangeModel->blockSignals(false);
}

void ItemEditWgt::setSubItemPtr(SubItemPtr ptr) {
  if (m_ptr == ptr) return;
  m_ptr = ptr;
  loadDataFromPtr();
}

void ItemEditWgt::initUi() {
  QRegExp rx("^[A-Za-z0-9_-]+$");
  ui->letName->setValidator(new QRegExpValidator(rx, this));

  QRegExp rx2("^[-A-Za-z0-9_+=%*/><]+$");
  ui->letUnit->setValidator(new QRegExpValidator(rx2, this));

  //[0]
  ui->cbbCalcType->addItem("C", (int)CalculateType::CT_C);

  ui->cbbCalcType->addItem("T1", (int)CalculateType::CT_T1);
  ui->cbbCalcType->addItem("C/T1", (int)CalculateType::CT_C_T1);
  ui->cbbCalcType->addItem("T1/C", (int)CalculateType::CT_T1_C);

  ui->cbbCalcType->addItem("T2", (int)CalculateType::CT_T2);
  ui->cbbCalcType->addItem("C/T2", (int)CalculateType::CT_C_T2);
  ui->cbbCalcType->addItem("T1/T2", (int)CalculateType::CT_T1_T2);
  ui->cbbCalcType->addItem("T2/C", (int)CalculateType::CT_T2_C);
  ui->cbbCalcType->addItem("T2/T1", (int)CalculateType::CT_T2_T1);

  ui->cbbCalcType->addItem("T3", (int)CalculateType::CT_T3);
  ui->cbbCalcType->addItem("C/T3", (int)CalculateType::CT_C_T3);
  ui->cbbCalcType->addItem("T1/T3", (int)CalculateType::CT_T1_T3);
  ui->cbbCalcType->addItem("T2/T3", (int)CalculateType::CT_T2_T3);
  ui->cbbCalcType->addItem("T3/C", (int)CalculateType::CT_T3_C);
  ui->cbbCalcType->addItem("T3/T1", (int)CalculateType::CT_T3_T1);
  ui->cbbCalcType->addItem("T3/T2", (int)CalculateType::CT_T3_T2);
}

void ItemEditWgt::loadDataFromPtr() {
  if (!m_ptr) return;
  m_blockSignal = true;  // 先阻断信号
  ui->letName->setText(m_ptr->m_name);
  ui->letUnit->setText(m_ptr->m_unit);
  ui->cbbDecimal->setCurrentIndex(static_cast<int>(m_ptr->m_decimal));
  ui->cbbCalcType->setCurrentIndex(static_cast<int>(m_ptr->m_calcType));
  ui->dsbxLineMin->setValue(m_ptr->m_lineMin);
  ui->dsbxLineMax->setValue(m_ptr->m_lineMax);

  loadRangeModel();

  m_blockSignal = false;
}

void ItemEditWgt::createLiveBindings() {
  auto bindText = [this](QLineEdit *le, QString SubItemPo::*member) {
    connect(
        le, &QLineEdit::textChanged, this,
        [this, member](const QString &v) {
          if (m_blockSignal || !m_ptr) return;
          m_ptr.data()->*member = v;
        },
        Qt::UniqueConnection);
  };

  auto bindSpinDouble = [this](QDoubleSpinBox *sb, double SubItemPo::*member) {
    connect(
        sb, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
        [this, member](double v) {
          if (m_blockSignal || !m_ptr) return;
          m_ptr.data()->*member = v;
        },
        Qt::UniqueConnection);
  };

  bindText(ui->letName, &SubItemPo::m_name);
  bindText(ui->letUnit, &SubItemPo::m_unit);
  bindSpinDouble(ui->dsbxLineMin, &SubItemPo::m_lineMin);
  bindSpinDouble(ui->dsbxLineMax, &SubItemPo::m_lineMax);

  connect(
      ui->cbbDecimal, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [this](int idx) {
        if (m_blockSignal || !m_ptr) return;
        m_ptr->m_decimal = idx;
      },
      Qt::UniqueConnection);

  connect(
      ui->cbbCalcType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [this](int idx) {
        if (m_blockSignal || !m_ptr) return;
        m_ptr->m_calcType = static_cast<CalculateType>(idx);
      },
      Qt::UniqueConnection);

  /* 单元格修改 -> onRangeItemChanged() */
  connect(m_rangeModel, &QStandardItemModel::itemChanged, this,
          &ItemEditWgt::onRangeItemChanged, Qt::UniqueConnection);
}

void ItemEditWgt::onRangeItemChanged(QStandardItem *item) {
  if (!item || !m_ptr) return;

  int row = item->data(Qt::UserRole).toInt();
  if (row >= m_ptr->m_rangePtrVect.size()) return;

  auto rp = m_ptr->m_rangePtrVect[row];
  switch (item->column()) {
    case 0:
      rp->m_minValue = item->text().toDouble();
      break;
    case 1:
      rp->m_maxValue = item->text().toDouble();
      break;
    case 2:
      rp->m_label = item->text();
      break;
    default:
      break;
  }
}
