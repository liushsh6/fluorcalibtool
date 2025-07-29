#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QButtonGroup>
#include <QMainWindow>

#include "Widgets/Page/CalibPageWgt.h"
#include "Widgets/Page/ItemPageWgt.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  enum SideBar {
    EHome = 0,
    EItem,
    ETest,
    EFitting,
    EGenerate,
    EDebug,
  };

 public:
  MainWindow(QWidget *parent = nullptr);
  ~MainWindow();

  void createDb();
  void createPages();

 private slots:

  void on_actionSave_triggered();

 private:
  Ui::MainWindow *ui;
  QButtonGroup *m_navBtnGroup;
};
#endif  // MAINWINDOW_H
