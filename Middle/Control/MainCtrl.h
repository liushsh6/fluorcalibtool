#ifndef MAINCTRL_H
#define MAINCTRL_H

#include <QObject>

#include "Singleton.h"

class MainCtrl : public QObject, public Singleton<MainCtrl> {
  Q_OBJECT
  explicit MainCtrl(QObject *parent = nullptr);
  friend class Singleton<MainCtrl>;

 public:
  // 1

 private:
  // 2
 signals:
};

#endif  // MAINCTRL_H
