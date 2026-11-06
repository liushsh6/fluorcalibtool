#ifndef SUBITEMWGT_H
#define SUBITEMWGT_H

#include "database/po/ItemPo.h"
#include <QWidget>

namespace Ui {
class SubItemWgt;
}

// Detection target parameters only. Range profiles live on the reagent.
class SubItemWgt : public QWidget {
  Q_OBJECT
public:
  explicit SubItemWgt(QWidget *parent = nullptr);
  ~SubItemWgt();
  void setDetectionItem(const SubItemPo &item);
  SubItemPo detectionItem() const { return m_item; }
signals:
  void valueChange();

private:
  void initUi();
  void loadData();
  void createLiveBindings();
  Ui::SubItemWgt *ui;
  bool m_blockSignal = false;
  SubItemPo m_item;
};
#endif // SUBITEMWGT_H
