#ifndef SUBITEMWGT_H
#define SUBITEMWGT_H

#include <QStandardItemModel>
#include <QWidget>

#include "database/po/ItemPo.h"
#include "database/po/SubItemPo.h"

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

  bool rangeIsInvalid() const;
  bool normalRangeIsInvalid() const;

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
  Ui::SubItemWgt *ui;

  bool m_blockSignal = false;
  QStandardItemModel *m_rangeModel = nullptr;

  SubItemPtr m_ptr;
  RangePtrVect m_delRangeVect;
};

#endif  // SUBITEMWGT_H
