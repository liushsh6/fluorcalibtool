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
  RangePtrVect delRangeVect() { return m_delRangeVect; }

 signals:
  void valueChange();

 private:
  void initUi();
  void initRangeTable();
  void loadRangeModel();
  void loadDataFromPtr();
  void createLiveBindings();

 private slots:
  void onRangeItemChanged(QStandardItem *item);

  void on_btnAdd_clicked();

  void on_btnMinus_clicked();

 private:
  Ui::ItemEditWgt *ui;

  bool m_blockSignal = false;
  QStandardItemModel *m_rangeModel = nullptr;

  SubItemPtr m_ptr;
  RangePtrVect m_delRangeVect;
};

#endif  // ITEMEDITWGT_H
