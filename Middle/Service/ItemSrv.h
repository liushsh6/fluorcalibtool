#ifndef ITEMSRV_H
#define ITEMSRV_H

#include <QObject>

#include "Singleton.h"

class ItemSrv : public QObject, public Singleton<ItemSrv> {
  Q_OBJECT
  explicit ItemSrv(QObject *parent = nullptr);

 public:
  // 1
 private:
  // 2

 signals:
};

#endif  // ITEMSRV_H
