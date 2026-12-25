#include "SubItemWgt.h"

#include "ui_SubItemWgt.h"
#include <QComboBox>
#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

SubItemWgt::SubItemWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::SubItemWgt) {
  ui->setupUi(this);
  initUi();
  createLiveBindings();
}

SubItemWgt::~SubItemWgt() { delete ui; }

void SubItemWgt::setDetectionItem(const SubItemPo &item) {
  m_item = item;
  loadData();
}

void SubItemWgt::initUi() {
  ui->cbbConcentrationVisibility->setItemData(0, false);
  ui->cbbConcentrationVisibility->setItemData(1, true);
  //QRegularExpression namePattern(
  //    QStringLiteral("^[\\p{L}\\p{N}_/-]+$"),
  //    QRegularExpression::UseUnicodePropertiesOption);
  //ui->letName->setValidator(new QRegularExpressionValidator(namePattern, this));
  QRegularExpression unitPattern(
      QStringLiteral("^[-\\p{L}\\p{N}_+=%*/><]+$"),
      QRegularExpression::UseUnicodePropertiesOption);
  ui->letUnit->setValidator(new QRegularExpressionValidator(unitPattern, this));

  QRegularExpression re_with_cn_empty(
      QStringLiteral("^[\\p{L}\\p{N}_/-](?:[\\p{L}\\p{N}_/"
                     "\\x{0020}\\x{3000}-]*[\\p{L}\\p{N}_/-])?$"),
      QRegularExpression::UseUnicodePropertiesOption);
  ui->letName->setValidator(
      new QRegularExpressionValidator(re_with_cn_empty, this));
}

void SubItemWgt::loadData() {
  m_blockSignal = true;
  ui->letName->setMaxLength(qMax(ui->letName->maxLength(), m_item.name.size()));
  ui->letUnit->setMaxLength(qMax(ui->letUnit->maxLength(), m_item.unit.size()));
  ui->letName->setText(m_item.name);
  ui->letUnit->setText(m_item.unit);
  ui->cbbDecimal->setCurrentIndex(static_cast<int>(m_item.decimal));
  ui->cbbConcentrationVisibility->setCurrentIndex(
      ui->cbbConcentrationVisibility->findData(m_item.hideConcentration));
  ui->wgtCalcType->setValue(PeakType(m_item.p1), PeakType(m_item.p2),
                            PeakType(m_item.p3),
                            FormulaType(m_item.formulaType));
  m_blockSignal = false;
}

void SubItemWgt::createLiveBindings() {
  const auto bindText = [this](QLineEdit *edit, QString SubItemPo::*member) {
    connect(edit, &QLineEdit::textChanged, this,
            [this, member](const QString &value) {
              if (m_blockSignal)
                return;
              m_item.*member = value.trimmed();
              emit valueChange();
            });
  };
  bindText(ui->letName, &SubItemPo::name);
  bindText(ui->letUnit, &SubItemPo::unit);
  connect(ui->cbbConcentrationVisibility,
          qOverload<int>(&QComboBox::currentIndexChanged), this,
          [this](int index) {
            if (m_blockSignal || index < 0)
              return;
            m_item.hideConcentration =
                ui->cbbConcentrationVisibility->itemData(index).toBool();
            emit valueChange();
          });
  connect(ui->cbbDecimal, qOverload<int>(&QComboBox::currentIndexChanged), this,
          [this](int index) {
            if (m_blockSignal || index < 0)
              return;
            m_item.decimal = index;
            emit valueChange();
          });
  connect(ui->wgtCalcType, &FormulaCfgWgt::valueChange, this,
          [this](PeakType p1, PeakType p2, PeakType p3, FormulaType formula) {
            if (m_blockSignal)
              return;
            m_item.p1 = qint64(p1);
            m_item.p2 = qint64(p2);
            m_item.p3 = qint64(p3);
            m_item.formulaType = qint64(formula);
            emit valueChange();
          });
}
