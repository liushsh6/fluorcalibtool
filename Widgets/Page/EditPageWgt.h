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
  void on_cbbSubItemSize_currentIndexChanged(int index);

  void on_cbxIsTop_checkStateChanged(const Qt::CheckState &arg1);

  void on_cbxIsBootom_checkStateChanged(const Qt::CheckState &arg1);

 private:
  void bindUiToItem();
  void loadItemToUi(const ItemPtr &p);

 private:
  Ui::EditPageWgt *ui;
  QVector<ItemEditWgt *> m_subItemWgtVect;
};

#endif  // EDITPAGEWGT_H
