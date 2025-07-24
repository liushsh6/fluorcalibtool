#ifndef ITEMEDITWGT_H
#define ITEMEDITWGT_H

#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/ItemPo.h"
#include "Database/Po/SubItemPo.h"

namespace Ui {
class ItemEditWgt;
}

class ItemEditWgt : public QWidget {
  Q_OBJECT

 public:
  explicit ItemEditWgt(QWidget *parent = nullptr);
  ~ItemEditWgt();

 private:
  Ui::ItemEditWgt *ui;
};

#endif  // ITEMEDITWGT_H
