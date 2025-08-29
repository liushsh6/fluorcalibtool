#ifndef SUBITEMWGT_H
#define SUBITEMWGT_H

#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/ItemPo.h"
#include "Database/Po/SubItemPo.h"

namespace Ui {
class SubItemWgt;
}

class SubItemWgt : public QWidget {
  Q_OBJECT

 public:
  explicit SubItemWgt(QWidget *parent = nullptr);
  ~SubItemWgt();

  void setSubItemPtr(SubItemPtr ptr);
  RangePtrVect delRangeVect() { return m_delRangeVect; }
  void clearDelRangeVect() { m_delRangeVect.clear(); }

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

  void on_dsbxLineMin_valueChanged(double arg1);

  void on_dsbxLineMax_valueChanged(double arg1);

 private:
  Ui::SubItemWgt *ui;

  bool m_blockSignal = false;
  QStandardItemModel *m_rangeModel = nullptr;

  SubItemPtr m_ptr;
  RangePtrVect m_delRangeVect;
};

#endif  // SUBITEMWGT_H
