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

  void setSubItemPtr(SubItemPtr ptr);

 private:
  void initUi();
  void initRangeTable();
  void loadRangeModel();
  void loadDataFromPtr();
  void createLiveBindings();

 private slots:
  void onRangeItemChanged(QStandardItem *item);

 private:
  Ui::ItemEditWgt *ui;

  SubItemPtr m_ptr;
  bool m_blockSignal = false;
  QStandardItemModel *m_rangeModel = nullptr;
};

#endif  // ITEMEDITWGT_H
