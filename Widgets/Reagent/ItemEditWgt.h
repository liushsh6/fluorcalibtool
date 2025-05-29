#ifndef ITEMEDITWGT_H
#define ITEMEDITWGT_H

#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/ItemGroupPo.h"
#include "Database/Po/ItemPo.h"

namespace Ui {
class ItemEditWgt;
}

class ItemEditWgt : public QWidget {
  Q_OBJECT

 public:
  explicit ItemEditWgt(QWidget *parent = nullptr);
  ~ItemEditWgt();

  void setItemPtr(ItemPtr itemPtr);
  void saveItem();

  void setLineRange(double min, double max);
  void getLineRange(double &min, double &max);

 signals:
  void decimalsChange(int);
  void calculateTypeChange(CalculateType);

  void valueChange();

 private slots:
  void on_btnAdd_clicked();

  void on_btnMinus_clicked();

  void on_cbbDecimal_currentIndexChanged(int index);

  void on_cbbCalc_currentIndexChanged(int index);

 private slots:
  void valueChangeSlot();

 private:
  Ui::ItemEditWgt *ui;

  ItemPtr m_itemPtr;
  QStandardItemModel *m_rangeModel;
};

#endif  // ITEMEDITWGT_H
