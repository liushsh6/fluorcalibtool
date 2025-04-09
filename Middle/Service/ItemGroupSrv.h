#ifndef ITEMGROUPSRV_H
#define ITEMGROUPSRV_H

#include <QObject>

#include "Singleton.h"

class ItemGroupSrv : public QObject, public Singleton<ItemGroupSrv> {
  Q_OBJECT
  explicit ItemGroupSrv(QObject *parent = nullptr);

 public:
 signals:
};

#endif  // ITEMGROUPSRV_H
