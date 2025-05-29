#ifndef MAINCTRL_H
#define MAINCTRL_H

#include <QObject>
#include <QStatusBar>

#include "MainWindow.h"
#include "Singleton.h"

class MainCtrl : public QObject, public Singleton<MainCtrl> {
  Q_OBJECT
  explicit MainCtrl(QObject *parent = nullptr);
  friend class Singleton<MainCtrl>;

 public:
  void setMainWin(MainWindow *win);
  MainWindow *mainWin();

  QString version();

 private:
  MainWindow *m_win;

 signals:
};

#endif  // MAINCTRL_H
