#ifndef CARDPAGEWGT_H
#define CARDPAGEWGT_H

#include <QTimer>
#include <QWidget>

#include "CardReader/CardReader.h"
#include "Database/Po/ItemPo.h"

namespace Ui {
class CardPageWgt;
}

class CardPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit CardPageWgt(QWidget *parent = nullptr);
  ~CardPageWgt();

 private:
  Ui::CardPageWgt *ui;
};

#endif  // CARDPAGEWGT_H
