#include "SubItemWgt.h"

#include <QMessageBox>
#include <QSignalBlocker>

#include "database/po/NormalRange.h"
#include "database/po/RangePo.h"
#include "database/po/SubItemPo.h"
#include "middle/delegate/DoubleSpinBoxDelegate.h"
#include "middle/delegate/LineEditDelegate.h"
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
  m_rangeModel = new QStandardItemModel(6, 4, this);
  m_rangeModel->setHeaderData(0, Qt::Horizontal, tr("最小值"));
  m_rangeModel->setHeaderData(1, Qt::Horizontal, tr("最大值"));
  m_rangeModel->setHeaderData(2, Qt::Horizontal, tr("标签"));
  m_rangeModel->setHeaderData(3, Qt::Horizontal, tr("正常范围"));
  for (int row = 0; row < 6; ++row) {
    auto *item = new QStandardItem;
    item->setCheckable(true);
    item->setEditable(false);
    item->setCheckState(Qt::Unchecked);
    m_rangeModel->setItem(row, 3, item);
  }
  ui->tableVRange->setModel(m_rangeModel);

  auto *dsd = new DoubleSpinBoxDelegate();
  dsd->setRange(0, 9999999);
  ui->tableVRange->setItemDelegateForColumn(0, dsd);
  dsd = new DoubleSpinBoxDelegate();
  dsd->setRange(0, 9999999);
  ui->tableVRange->setItemDelegateForColumn(1, dsd);
  ui->tableVRange->setItemDelegateForColumn(
      2,
      new LineEditDelegate(
          20, QStringLiteral("^[-\\p{L}\\p{N}_+=%*/>< ↑↓←→\u4e00-\u9fa5]+$")));
  ui->tableVRange->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  ui->tableVRange->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
  ui->tableVRange->horizontalHeader()->resizeSection(3, 92);
}

void SubItemWgt::loadRangeModel() {
  if (!m_ptr)
    return;

  QSignalBlocker blocker(m_rangeModel);
  const auto &vect = m_ptr->m_rangePtrVect;
  for (int r = 0; r < 6; ++r) {
    ui->tableVRange->setRowHidden(r, (r >= vect.size()));
    if (r < vect.size()) {
      const auto &rp = vect.at(r);
      m_rangeModel->setData(m_rangeModel->index(r, 0), rp->m_minValue);
      m_rangeModel->setData(m_rangeModel->index(r, 1), rp->m_maxValue);
      m_rangeModel->setData(m_rangeModel->index(r, 2), rp->m_label);
      m_rangeModel->setData(m_rangeModel->index(r, 3),
                            rp->m_isNormal ? Qt::Checked : Qt::Unchecked,
                            Qt::CheckStateRole);
    } else {
      m_rangeModel->setData(m_rangeModel->index(r, 3), Qt::Unchecked,
                            Qt::CheckStateRole);
    }
  }
}

void SubItemWgt::setSubItemPtr(SubItemPtr ptr) {
  if (m_ptr == ptr)
    return;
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
}

void SubItemWgt::loadDataFromPtr() {
  if (!m_ptr)
    return;
  m_blockSignal = true; // 先阻断信号
  ui->letName->setText(m_ptr->m_name);
  ui->letUnit->setText(m_ptr->m_unit);
  ui->cbbDecimal->setCurrentIndex(static_cast<int>(m_ptr->m_decimal));
  ui->cbbTestType->setCurrentIndex((m_ptr->m_flags & 0x1u) ? 1 : 0);

  ui->wgtCalcType->setValue(m_ptr->m_p1, m_ptr->m_p2, m_ptr->m_p3,
                            m_ptr->m_formulaType);
  // ui->cbbCalcType->setCurrentIndex(static_cast<int>(m_ptr->m_calcType));

  loadRangeModel();

  m_blockSignal = false;
}

void SubItemWgt::createLiveBindings() {
  auto bindText = [this](QLineEdit *le, QString SubItemPo::*member) {
    connect(
        le, &QLineEdit::textChanged, this,
        [this, member](const QString &v) {
          if (m_blockSignal || !m_ptr)
            return;
          m_ptr.data()->*member = v;
          emit valueChange();
        },
        Qt::UniqueConnection);
  };

  bindText(ui->letName, &SubItemPo::m_name);
  bindText(ui->letUnit, &SubItemPo::m_unit);

  connect(
      ui->cbbTestType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [this](int idx) {
        if (m_blockSignal || !m_ptr || idx < 0)
          return;
        m_ptr->m_flags = (m_ptr->m_flags & ~0x1u) | static_cast<quint32>(idx == 1);
        emit valueChange();
      },
      Qt::UniqueConnection);

  connect(
      ui->cbbDecimal, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [this](int idx) {
        if (m_blockSignal || !m_ptr)
          return;
        m_ptr->m_decimal = idx;
        emit valueChange();
      },
      Qt::UniqueConnection);

  connect(
      ui->wgtCalcType, &FormulaCfgWgt::valueChange, this,
      [this](PeakType p1, PeakType p2, PeakType p3, FormulaType ft) {
        if (m_blockSignal || !m_ptr)
          return;

        m_ptr->m_p1 = p1;
        m_ptr->m_p2 = p2;
        m_ptr->m_p3 = p3;
        m_ptr->m_formulaType = ft;

        emit valueChange();
      },
      Qt::UniqueConnection);

  connect(m_rangeModel, &QStandardItemModel::itemChanged, this,
          &SubItemWgt::onRangeItemChanged, Qt::UniqueConnection);
}

void SubItemWgt::onRangeItemChanged(QStandardItem *item) {
  if (!item || !m_ptr)
    return;

  const int row = item->row();
  if (row < 0 || row >= m_ptr->m_rangePtrVect.size())
    return;

  auto rp = m_ptr->m_rangePtrVect[row];
  if (item->column() == 3) {
    if (item->checkState() == Qt::Unchecked) {
      if (rp->m_isNormal) {
        QSignalBlocker blocker(m_rangeModel);
        item->setCheckState(Qt::Checked);
      }
      return;
    }
    if (item->checkState() != Qt::Checked ||
        !normal_range::select(m_ptr->m_rangePtrVect, row))
      return;
    loadRangeModel(); // signal-blocked refresh of all other checkboxes
    emit valueChange();
    return;
  }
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
  if (!m_ptr || m_ptr->m_rangePtrVect.size() >= 6)
    return;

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

  rangePtr->m_isNormal = false; // a restored row must not retain an old selection
  rangePtr->m_subItemPtr = m_ptr;
  m_ptr->m_rangePtrVect.append(rangePtr);
  loadRangeModel();
  emit valueChange();
}

void SubItemWgt::on_btnMinus_clicked() {
  if (!m_ptr || m_ptr->m_rangePtrVect.size() <= 1) return;
  if (m_ptr->m_rangePtrVect.last()->m_isNormal) {
    QMessageBox::information(this, tr("提示"),
                             tr("请先选择其他正常范围，再删除当前范围。"));
    return;
  }
  auto rangePtr = m_ptr->m_rangePtrVect.takeLast();
  m_delRangeVect.append(rangePtr);
  loadRangeModel();
  emit valueChange();
}

bool SubItemWgt::normalRangeIsInvalid() const {
  return !m_ptr || !normal_range::isValid(m_ptr->m_rangePtrVect);
}

bool SubItemWgt::rangeIsInvalid() const {
  if (m_ptr.isNull())
    return true; // 没有绑定子项目时跳过校验

  for (int i = 0; i < m_ptr->m_rangePtrVect.size(); i++) {
    // LOG_DEBUG << "---" << m_ptr->m_rangePtrVect[i]->m_minValue
    //           << m_ptr->m_rangePtrVect[i]->m_maxValue;

    if (m_ptr->m_rangePtrVect[i]->m_minValue >=
        m_ptr->m_rangePtrVect[i]->m_maxValue)
      return false;
  }

  return true;
}
