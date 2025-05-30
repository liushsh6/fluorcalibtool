#include "MainCtrl.h"

MainCtrl::MainCtrl(QObject *parent) : QObject{parent} {}

void MainCtrl::setMainWin(MainWindow *win) { m_win = win; }

MainWindow *MainCtrl::mainWin() { return m_win; }

QString MainCtrl::version() { return QString("V0.5.10"); }
