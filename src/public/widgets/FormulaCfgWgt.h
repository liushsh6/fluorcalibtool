#ifndef FORMULACFGWGT_H
#define FORMULACFGWGT_H

#include <QGroupBox>
#include <QWidget>

#include "database/calibfit/fluor/PoDef.h"

namespace Ui {
class FormulaCfgWgt;
}

class FormulaCfgWgt : public QWidget {
  Q_OBJECT

public:
  explicit FormulaCfgWgt(QWidget *parent = nullptr);
  ~FormulaCfgWgt();

  void setValue(PeakType p1, PeakType p2, PeakType p3, FormulaType formulaType);
  void getValue(PeakType &p1, PeakType &p2, PeakType &p3,
                FormulaType &formulaType);

signals:
  void valueChange(PeakType p1, PeakType p2, PeakType p3,
                   FormulaType formulaType);

private:
  void updatePreview();
  Ui::FormulaCfgWgt *ui;
};

#endif // FORMULACFGWGT_H
