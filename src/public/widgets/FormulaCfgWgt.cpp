#include "FormulaCfgWgt.h"
#include "ui_FormulaCfgWgt.h"

#include <QSignalBlocker>

FormulaCfgWgt::FormulaCfgWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::FormulaCfgWgt) {
  ui->setupUi(this);
  //   this->setTitle(tr("幅值公式"));
  setStyleSheet("QGroupBox{ margin-top:0; }");

  // 初始化公式下拉框
  ui->cbbFormulaType->clear();
  ui->cbbFormulaType->addItem("P1 / P2",
                              static_cast<int>(FormulaType::P1OverP2));
  ui->cbbFormulaType->addItem("P1", static_cast<int>(FormulaType::P1Only));
  ui->cbbFormulaType->addItem("P1 + P2",
                              static_cast<int>(FormulaType::P1PlusP2));
  ui->cbbFormulaType->addItem("P1 + P2 + P3",
                              static_cast<int>(FormulaType::P1PlusP2PlusP3));
  ui->cbbFormulaType->addItem("(P1 + P2) / P3",
                              static_cast<int>(FormulaType::P1PlusP2OverP3));
  ui->cbbFormulaType->addItem("P1 / (P1 + P2 + P3)",
                              static_cast<int>(
                                  FormulaType::P1OverP1PlusP2PlusP3));
  ui->cbbFormulaType->addItem("P1 / (P1 + P2)",
                              static_cast<int>(FormulaType::P1OverP1PlusP2));
  ui->cbbFormulaType->addItem("P1 / (P2 + P3)",
                              static_cast<int>(FormulaType::P1OverP2PlusP3));
  ui->cbbFormulaType->addItem("P1 / P2 / P3",
                              static_cast<int>(FormulaType::P1OverP2OverP3));

  ui->cbbP1->addItem("C", static_cast<int>(PeakType::PT_C));
  ui->cbbP2->addItem("C", static_cast<int>(PeakType::PT_C));
  ui->cbbP3->addItem("C", static_cast<int>(PeakType::PT_C));

  ui->cbbP1->addItem("T1", static_cast<int>(PeakType::PT_T1));
  ui->cbbP2->addItem("T1", static_cast<int>(PeakType::PT_T1));
  ui->cbbP3->addItem("T1", static_cast<int>(PeakType::PT_T1));

  ui->cbbP1->addItem("T2", static_cast<int>(PeakType::PT_T2));
  ui->cbbP2->addItem("T2", static_cast<int>(PeakType::PT_T2));
  ui->cbbP3->addItem("T2", static_cast<int>(PeakType::PT_T2));

  ui->cbbP1->addItem("T3", static_cast<int>(PeakType::PT_T3));
  ui->cbbP2->addItem("T3", static_cast<int>(PeakType::PT_T3));
  ui->cbbP3->addItem("T3", static_cast<int>(PeakType::PT_T3));

  ui->cbbP1->addItem("T4", static_cast<int>(PeakType::PT_T4));
  ui->cbbP2->addItem("T4", static_cast<int>(PeakType::PT_T4));
  ui->cbbP3->addItem("T4", static_cast<int>(PeakType::PT_T4));

  auto emitCurrentValue = [this]() {
    updatePreview();
    auto p1 = static_cast<PeakType>(ui->cbbP1->currentData().toInt());
    auto p2 = static_cast<PeakType>(ui->cbbP2->currentData().toInt());
    auto p3 = static_cast<PeakType>(ui->cbbP3->currentData().toInt());
    auto formulaType =
        static_cast<FormulaType>(ui->cbbFormulaType->currentData().toInt());

    emit valueChange(p1, p2, p3, formulaType);
  };

  connect(ui->cbbFormulaType,
          QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          [emitCurrentValue](int) { emitCurrentValue(); });
  connect(ui->cbbP1, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          [emitCurrentValue](int) { emitCurrentValue(); });
  connect(ui->cbbP2, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          [emitCurrentValue](int) { emitCurrentValue(); });
  connect(ui->cbbP3, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          [emitCurrentValue](int) { emitCurrentValue(); });
  updatePreview();
}

FormulaCfgWgt::~FormulaCfgWgt() { delete ui; }

void FormulaCfgWgt::setValue(PeakType p1, PeakType p2, PeakType p3,
                             FormulaType formulaType) {
  const QSignalBlocker p1Blocker(ui->cbbP1);
  const QSignalBlocker p2Blocker(ui->cbbP2);
  const QSignalBlocker p3Blocker(ui->cbbP3);
  const QSignalBlocker formulaBlocker(ui->cbbFormulaType);

  auto setComboByEnum = [](QComboBox *cbb, int v) {
    const int idx = cbb->findData(v);
    if (idx >= 0)
      cbb->setCurrentIndex(idx);
  };

  setComboByEnum(ui->cbbP1, static_cast<int>(p1));
  setComboByEnum(ui->cbbP2, static_cast<int>(p2));
  setComboByEnum(ui->cbbP3, static_cast<int>(p3));
  setComboByEnum(ui->cbbFormulaType, static_cast<int>(formulaType));
  updatePreview();
}

void FormulaCfgWgt::getValue(PeakType &p1, PeakType &p2, PeakType &p3,
                             FormulaType &formulaType) {
  p1 = (PeakType)ui->cbbP1->currentData().toInt();
  p2 = (PeakType)ui->cbbP2->currentData().toInt();
  p3 = (PeakType)ui->cbbP3->currentData().toInt();
  formulaType = (FormulaType)ui->cbbFormulaType->currentData().toInt();
}

void FormulaCfgWgt::updatePreview() {
  QString expression = ui->cbbFormulaType->currentText();
  expression.replace(QStringLiteral("P1"), ui->cbbP1->currentText());
  expression.replace(QStringLiteral("P2"), ui->cbbP2->currentText());
  expression.replace(QStringLiteral("P3"), ui->cbbP3->currentText());
  ui->lblPreview->setText(expression);
}
