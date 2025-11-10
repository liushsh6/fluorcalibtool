#include "FormulaCfgWgt.h"
#include "ui_FormulaCfgWgt.h"

FormulaCfgWgt::FormulaCfgWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::FormulaCfgWgt) {
  ui->setupUi(this);
  //   this->setTitle(tr("幅值公式"));
  setStyleSheet("QGroupBox{ margin-top:0; }");

  // 初始化公式下拉框
  ui->cbbFormulaType->clear();
  ui->cbbFormulaType->addItem("P1 / P2", (int8_t)(FormulaType::P1OverP2));
  ui->cbbFormulaType->addItem("P1", (int8_t)(FormulaType::P1Only));
  ui->cbbFormulaType->addItem("P1 + P2", (int8_t)(FormulaType::P1PlusP2));
  ui->cbbFormulaType->addItem("P1 + P2 + P3",
                              (int8_t)(FormulaType::P1PlusP2PlusP3));
  ui->cbbFormulaType->addItem("(P1 + P2) / P3",
                              (int8_t)(FormulaType::P1PlusP2OverP3));
  ui->cbbFormulaType->addItem("P1 / (P1 + P2 + P3)",
                              (int8_t)(FormulaType::P1OverP1PlusP2PlusP3));
  ui->cbbFormulaType->addItem("P1 / (P1 + P2)",
                              (int8_t)(FormulaType::P1OverP1PlusP2));
  ui->cbbFormulaType->addItem("P1 / (P2 + P3)",
                              (int8_t)(FormulaType::P1OverP2PlusP3));
  ui->cbbFormulaType->addItem("P1 / P2 / P3",
                              (int8_t)(FormulaType::P1OverP2OverP3));

  ui->cbbP1->addItem("X1", (int8_t)PeakType::PT_X1);
  ui->cbbP2->addItem("X1", (int8_t)PeakType::PT_X1);
  ui->cbbP3->addItem("X1", (int8_t)PeakType::PT_X1);

  ui->cbbP1->addItem("X2", (int8_t)PeakType::PT_X2);
  ui->cbbP2->addItem("X2", (int8_t)PeakType::PT_X2);
  ui->cbbP3->addItem("X2", (int8_t)PeakType::PT_X2);

  ui->cbbP1->addItem("X3", (int8_t)PeakType::PT_X3);
  ui->cbbP2->addItem("X3", (int8_t)PeakType::PT_X3);
  ui->cbbP3->addItem("X3", (int8_t)PeakType::PT_X3);

  ui->cbbP1->addItem("X4", (int8_t)PeakType::PT_X4);
  ui->cbbP2->addItem("X4", (int8_t)PeakType::PT_X4);
  ui->cbbP3->addItem("X4", (int8_t)PeakType::PT_X4);

  connect(ui->cbbFormulaType,
          QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          [this](int) {
            auto p1 = (PeakType)ui->cbbP1->currentData().toInt();
            auto p2 = (PeakType)ui->cbbP2->currentData().toInt();
            auto p3 = (PeakType)ui->cbbP3->currentData().toInt();
            auto formulaType =
                (FormulaType)ui->cbbFormulaType->currentData().toInt();

            emit valueChange(p1, p2, p3, formulaType);
          });
}

FormulaCfgWgt::~FormulaCfgWgt() { delete ui; }

void FormulaCfgWgt::setValue(PeakType p1, PeakType p2, PeakType p3,
                             FormulaType formulaType) {

  auto setComboByEnum = [](QComboBox *cbb, int8_t v) {
    const int idx = cbb->findData(QVariant::fromValue(v));
    if (idx >= 0)
      cbb->setCurrentIndex(idx);
  };

  setComboByEnum(ui->cbbP1, (uint8_t)p1);
  setComboByEnum(ui->cbbP2, (uint8_t)p2);
  setComboByEnum(ui->cbbP3, (uint8_t)p3);
  setComboByEnum(ui->cbbFormulaType, (uint8_t)formulaType);
}

void FormulaCfgWgt::getValue(PeakType &p1, PeakType &p2, PeakType &p3,
                             FormulaType &formulaType) {
  p1 = (PeakType)ui->cbbP1->currentData().toInt();
  p2 = (PeakType)ui->cbbP2->currentData().toInt();
  p3 = (PeakType)ui->cbbP3->currentData().toInt();
  formulaType = (FormulaType)ui->cbbFormulaType->currentData().toInt();
}