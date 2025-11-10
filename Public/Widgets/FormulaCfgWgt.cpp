#include "FormulaCfgWgt.h"
#include "ui_FormulaCfgWgt.h"

FormulaCfgWgt::FormulaCfgWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::FormulaCfgWgt) {
  ui->setupUi(this);
  //   this->setTitle(tr("幅值公式"));
  setStyleSheet("QGroupBox{ margin-top:0; }");
}

FormulaCfgWgt::~FormulaCfgWgt() { delete ui; }
