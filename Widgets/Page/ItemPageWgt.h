#ifndef ITEMPAGEWGT_H
#define ITEMPAGEWGT_H

#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/ItemPo.h"
#include "Widgets/Reagent/IPage.h"

namespace Ui {
class ItemPageWgt;
}

class ItemEditWgt;
class ItemPageWgt : public QWidget, public IPage {
  Q_OBJECT

 public:
  explicit ItemPageWgt(QWidget *parent = nullptr);
  ~ItemPageWgt();

  void showEvent(QShowEvent *e) override;

  void save() override;

 signals:
  void valueChange();

 private slots:
  void onPeakItemChanged(QStandardItem *item);

  void on_cbbSubItemSize_currentIndexChanged(int index);

  void on_cbbPeakSize_currentIndexChanged(int index);

  void on_cbxIsTop_clicked(bool checked);

  void on_cbxIsBootom_clicked(bool checked);

 private:
  void initTable();

  void bindUiToItem();
  void loadItemToUi(const ItemPtr &p);
  void loadPeakModel(const ItemPtr &ptr);

  void adjustPeakCount(int newCount);
  void adjustSubItemCount(int newCount);

 private:
  Ui::ItemPageWgt *ui;
  QVector<ItemEditWgt *> m_subItemWgtVect;

  QStandardItemModel *m_peakModel = nullptr;
  QStandardItemModel *m_sampTypeModel = nullptr;

  PeakPtrVect m_delPeakVect;
  SubItemPtrVect m_delSubItemVect;
};

#endif  // ITEMPAGEWGT_H
