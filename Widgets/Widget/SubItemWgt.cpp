#include "SubItemWgt.h"

#include <QMessageBox>

#include "Database/Po/RangePo.h"
#include "Database/Po/SubItemPo.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/LineEditDelegate.h"
#include "ui_SubItemWgt.h"

SubItemWgt::SubItemWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::SubItemWgt) {
  ui->setupUi(this);

  initUi();
  initRangeTable();
  createLiveBindings();
}

SubItemWgt::~SubItemWgt() { delete ui; }

void SubItemWgt::initRangeTable() {
  m_rangeModel = new QStandardItemModel(6, 3, this);
  m_rangeModel->setHeaderData(0, Qt::Horizontal, tr("最小值"));
  m_rangeModel->setHeaderData(1, Qt::Horizontal, tr("最大值"));
  m_rangeModel->setHeaderData(2, Qt::Horizontal, tr("标签"));
  ui->tableVRange->setModel(m_rangeModel);

  auto *dsd = new DoubleSpinBoxDelegate();
  dsd->setRange(0, 9999999);
  ui->tableVRange->setItemDelegateForColumn(0, dsd);
  dsd = new DoubleSpinBoxDelegate();
  dsd->setRange(0, 9999999);
  ui->tableVRange->setItemDelegateForColumn(1, dsd);
  ui->tableVRange->setItemDelegateForColumn(
      2, new LineEditDelegate(
             10, QStringLiteral("^[-\\p{L}\\p{N}_+=%*/><\u4e00-\u9fa5]+$")));
  ui->tableVRange->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
}

void SubItemWgt::loadRangeModel() {
  if (!m_ptr) return;

  m_rangeModel->blockSignals(true);
  const auto &vect = m_ptr->m_rangePtrVect;
  for (int r = 0; r < 6; ++r) {
    ui->tableVRange->setRowHidden(r, (r >= vect.size()));
    if (r < vect.size()) {
      const auto &rp = vect.at(r);
      m_rangeModel->setData(m_rangeModel->index(r, 0), rp->m_minValue);
      m_rangeModel->setData(m_rangeModel->index(r, 1), rp->m_maxValue);
      m_rangeModel->setData(m_rangeModel->index(r, 2), rp->m_label);
    }
  }

  m_rangeModel->blockSignals(false);
}

void SubItemWgt::setSubItemPtr(SubItemPtr ptr) {
  if (m_ptr == ptr) return;
  m_ptr = ptr;
  loadDataFromPtr();
}

void SubItemWgt::initUi() {
  QRegularExpression re(QStringLiteral("^[\\p{L}\\p{N}_-]+$"),
                        QRegularExpression::UseUnicodePropertiesOption);
  ui->letName->setValidator(new QRegularExpressionValidator(re, this));

  QRegularExpression re2(
      QStringLiteral("^[-\\p{L}\\p{N}_+=%*/><\u4e00-\u9fa5]+$"),
      QRegularExpression::UseUnicodePropertiesOption);
  ui->letUnit->setValidator(new QRegularExpressionValidator(re2, this));

  //[0]
  ui->cbbCalcType->addItem("X1", (int)CalculateType::CT_X1);

  ui->cbbCalcType->addItem("X2", (int)CalculateType::CT_X2);
  ui->cbbCalcType->addItem("X1/X2", (int)CalculateType::CT_X1_X2);
  ui->cbbCalcType->addItem("X2/X1", (int)CalculateType::CT_X2_X1);

  ui->cbbCalcType->addItem("X3", (int)CalculateType::CT_X3);
  ui->cbbCalcType->addItem("X1/X3", (int)CalculateType::CT_X1_X3);
  ui->cbbCalcType->addItem("X2/X3", (int)CalculateType::CT_X2_X3);
  ui->cbbCalcType->addItem("X3/X1", (int)CalculateType::CT_X3_X1);
  ui->cbbCalcType->addItem("X3/X2", (int)CalculateType::CT_X3_X2);

  ui->cbbCalcType->addItem("X4", (int)CalculateType::CT_X4);
  ui->cbbCalcType->addItem("X1/X4", (int)CalculateType::CT_X1_X4);
  ui->cbbCalcType->addItem("X2/X4", (int)CalculateType::CT_X2_X4);
  ui->cbbCalcType->addItem("X3/X4", (int)CalculateType::CT_X3_X4);
  ui->cbbCalcType->addItem("X4/X1", (int)CalculateType::CT_X4_X1);
  ui->cbbCalcType->addItem("X4/X2", (int)CalculateType::CT_X4_X2);
  ui->cbbCalcType->addItem("X4/X3", (int)CalculateType::CT_X4_X3);
}

void SubItemWgt::loadDataFromPtr() {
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

void SubItemWgt::createLiveBindings() {
  auto bindText = [this](QLineEdit *le, QString SubItemPo::*member) {
    connect(
        le, &QLineEdit::textChanged, this,
        [this, member](const QString &v) {
          if (m_blockSignal || !m_ptr) return;
          m_ptr.data()->*member = v;
          emit valueChange();
        },
        Qt::UniqueConnection);
  };

  auto bindSpinDouble = [this](QDoubleSpinBox *sb, float SubItemPo::*member) {
    connect(
        sb, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
        [this, member](double v) {
          if (m_blockSignal || !m_ptr) return;
          m_ptr.data()->*member = v;
          emit valueChange();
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
        emit valueChange();
      },
      Qt::UniqueConnection);

  connect(
      ui->cbbCalcType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [this](int idx) {
        if (m_blockSignal || !m_ptr) return;
        m_ptr->m_calcType = static_cast<CalculateType>(idx);
        emit valueChange();
      },
      Qt::UniqueConnection);

  connect(m_rangeModel, &QStandardItemModel::itemChanged, this,
          &SubItemWgt::onRangeItemChanged, Qt::UniqueConnection);
}

void SubItemWgt::onRangeItemChanged(QStandardItem *item) {
  if (!item || !m_ptr) return;

  int row = item->row();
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
  emit valueChange();
}

void SubItemWgt::on_btnAdd_clicked() {
  if (m_ptr->m_rangePtrVect.size() >= 6) return;

  RangePtr rangePtr;
  if (!m_delRangeVect.isEmpty()) {
    rangePtr = m_delRangeVect.takeLast();
  } else {
    rangePtr = QSharedPointer<RangePo>::create();
    rangePtr->m_id = -1;
    rangePtr->m_minValue = 0;
    rangePtr->m_maxValue = 100;
    rangePtr->m_label = "";
    rangePtr->m_subItemPtr = m_ptr;
  }

  ui->tableVRange->setRowHidden(m_ptr->m_rangePtrVect.size(), false);
  m_rangeModel->setData(m_rangeModel->index(m_ptr->m_rangePtrVect.size(), 0),
                        rangePtr->m_minValue);
  m_rangeModel->setData(m_rangeModel->index(m_ptr->m_rangePtrVect.size(), 1),
                        rangePtr->m_maxValue);
  m_rangeModel->setData(m_rangeModel->index(m_ptr->m_rangePtrVect.size(), 2),
                        rangePtr->m_label);
  m_ptr->m_rangePtrVect.append(rangePtr);
  emit valueChange();
}

void SubItemWgt::on_btnMinus_clicked() {
  if (m_ptr->m_rangePtrVect.size() <= 1) return;

  auto rangePtr = m_ptr->m_rangePtrVect.takeLast();
  m_delRangeVect.append(rangePtr);

  ui->tableVRange->setRowHidden(m_ptr->m_rangePtrVect.size(), true);
  emit valueChange();
}

void SubItemWgt::on_dsbxLineMin_valueChanged(double arg1) {
  ui->dsbxLineMax->setMinimum(arg1);
}

void SubItemWgt::on_dsbxLineMax_valueChanged(double arg1) {
  ui->dsbxLineMin->setMaximum(arg1);
}
