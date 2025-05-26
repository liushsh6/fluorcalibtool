#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QButtonGroup>
#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  enum SideBar {
    SB_Home = 0,
    SB_Edit,
    SB_Test,
    SB_Calib,
    SB_Card,
  };

 public:
  MainWindow(QWidget *parent = nullptr);
  ~MainWindow();

  void setSideBarText(SideBar sideBar, QString text);

  void enNavButton(bool en);
  QStatusBar *bar();

 public slots:
  void on_actionInstr_triggered();

 private slots:
  void on_actionLogin_triggered();

  void on_actionLogout_triggered();

 private:
  Ui::MainWindow *ui;
  QButtonGroup *m_navBtnGroup;
};
#endif  // MAINWINDOW_H
