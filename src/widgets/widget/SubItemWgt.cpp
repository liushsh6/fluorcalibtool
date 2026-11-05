#include "SubItemWgt.h"

#include <QComboBox>
#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include "ui_SubItemWgt.h"

SubItemWgt::SubItemWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::SubItemWgt) {
  ui->setupUi(this);
  initUi();
  createLiveBindings();
}

SubItemWgt::~SubItemWgt() { delete ui; }

void SubItemWgt::setSubItemPtr(SubItemPtr ptr) {
  if (m_ptr == ptr) return;
  m_ptr = ptr;
  loadDataFromPtr();
}

void SubItemWgt::initUi() {
  ui->cbbConcentrationVisibility->setItemData(0, false);
  ui->cbbConcentrationVisibility->setItemData(1, true);
  QRegularExpression namePattern(
      QStringLiteral("^[\\p{L}\\p{N}_-]+$"),
      QRegularExpression::UseUnicodePropertiesOption);
  ui->letName->setValidator(new QRegularExpressionValidator(namePattern, this));
  QRegularExpression unitPattern(
      QStringLiteral("^[-\\p{L}\\p{N}_+=%*/><]+$"),
      QRegularExpression::UseUnicodePropertiesOption);
  ui->letUnit->setValidator(new QRegularExpressionValidator(unitPattern, this));
}

void SubItemWgt::loadDataFromPtr() {
  if (!m_ptr) return;
  m_blockSignal = true;
  ui->letName->setText(m_ptr->m_name);
  ui->letUnit->setText(m_ptr->m_unit);
  ui->cbbDecimal->setCurrentIndex(static_cast<int>(m_ptr->m_decimal));
  ui->cbbConcentrationVisibility->setCurrentIndex(
      ui->cbbConcentrationVisibility->findData(m_ptr->m_hideConcentration));
  ui->wgtCalcType->setValue(m_ptr->m_p1, m_ptr->m_p2, m_ptr->m_p3,
                            m_ptr->m_formulaType);
  m_blockSignal = false;
}

void SubItemWgt::createLiveBindings() {
  const auto bindText = [this](QLineEdit *edit, QString SubItemPo::*member) {
    connect(edit, &QLineEdit::textChanged, this,
            [this, member](const QString &value) {
              if (m_blockSignal || !m_ptr) return;
              m_ptr.data()->*member = value;
              emit valueChange();
            });
  };
  bindText(ui->letName, &SubItemPo::m_name);
  bindText(ui->letUnit, &SubItemPo::m_unit);
  connect(ui->cbbConcentrationVisibility, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int index) {
            if (m_blockSignal || !m_ptr || index < 0) return;
            m_ptr->m_hideConcentration =
                ui->cbbConcentrationVisibility->itemData(index).toBool();
            emit valueChange();
          });
  connect(ui->cbbDecimal, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int index) {
            if (m_blockSignal || !m_ptr || index < 0) return;
            m_ptr->m_decimal = static_cast<quint32>(index);
            emit valueChange();
          });
  connect(ui->wgtCalcType, &FormulaCfgWgt::valueChange, this,
          [this](PeakType p1, PeakType p2, PeakType p3, FormulaType formula) {
            if (m_blockSignal || !m_ptr) return;
            m_ptr->m_p1 = p1;
            m_ptr->m_p2 = p2;
            m_ptr->m_p3 = p3;
            m_ptr->m_formulaType = formula;
            emit valueChange();
          });
}
