#ifndef FORMULACFGWGT_H
#define FORMULACFGWGT_H

#include <QGroupBox>
#include <QWidget>

namespace Ui {
class FormulaCfgWgt;
}

class FormulaCfgWgt : public QWidget {
  Q_OBJECT

public:
  explicit FormulaCfgWgt(QWidget *parent = nullptr);
  ~FormulaCfgWgt();

private:
  Ui::FormulaCfgWgt *ui;
};

#endif // FORMULACFGWGT_H
