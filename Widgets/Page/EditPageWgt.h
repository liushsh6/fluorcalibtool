#ifndef EDITPAGEWGT_H
#define EDITPAGEWGT_H

#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/ItemPo.h"

namespace Ui {
class EditPageWgt;
}

class ItemEditWgt;
class EditPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit EditPageWgt(QWidget *parent = nullptr);
  ~EditPageWgt();

  void showEvent(QShowEvent *e) override;

 private slots:
  void onPeakItemChanged(QStandardItem *item);

  void on_cbbSubItemSize_currentIndexChanged(int index);

  void on_cbxIsTop_checkStateChanged(const Qt::CheckState &arg1);

  void on_cbxIsBootom_checkStateChanged(const Qt::CheckState &arg1);

  void on_cbbPeakSize_currentIndexChanged(int index);

 private:
  void initTable();

  void bindUiToItem();
  void loadItemToUi(const ItemPtr &p);
  void loadPeakModel(const ItemPtr &ptr);

  void adjustPeakCount(int newCount);
  void adjustSubItemCount(int newCount);

 private:
  Ui::EditPageWgt *ui;
  QVector<ItemEditWgt *> m_subItemWgtVect;

  QStandardItemModel *m_peakModel = nullptr;
  QStandardItemModel *m_sampTypeModel = nullptr;

  PeakPtrVect m_delPeakVect;
  SubItemPtrVect m_delSubItemVect;
};

#endif  // EDITPAGEWGT_H
