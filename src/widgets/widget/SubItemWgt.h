#ifndef SUBITEMWGT_H
#define SUBITEMWGT_H

#include <QWidget>
#include "database/po/SubItemPo.h"

namespace Ui { class SubItemWgt; }

// Detection target parameters only. Range profiles live on the reagent.
class SubItemWgt : public QWidget {
  Q_OBJECT
public:
  explicit SubItemWgt(QWidget *parent = nullptr);
  ~SubItemWgt();
  void setSubItemPtr(SubItemPtr ptr);
signals:
  void valueChange();
private:
  void initUi();
  void loadDataFromPtr();
  void createLiveBindings();
  Ui::SubItemWgt *ui;
  bool m_blockSignal = false;
  SubItemPtr m_ptr;
};
#endif // SUBITEMWGT_H
