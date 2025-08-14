#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QButtonGroup>
#include <QMainWindow>

#include "Utils/Logger.h"
#include "Widgets/ClickableLabel.h"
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
  MainWindow(QWidget *parent = nullptr);
  ~MainWindow();
  void closeEvent(QCloseEvent *e) override;

  static void logFunc(QtMsgType type, const QMessageLogContext &context,
                      const QString &msg);

 private:
  void createUi();
  void createSet();
  void createDb();
  void createPages();
  void initStatusBar();

 private slots:
  void switchPage(int pageId, QVariant var = QVariant());

 private slots:
  void on_actionSave_triggered();

  void on_actionNet_triggered();

 private:
  Ui::MainWindow *ui;
  QButtonGroup *m_navBtnGroup;
  ClickableLabel *m_netLed;

  /** @brief:   项目日志 **/
  static Logger *g_log;
};
#endif  // MAINWINDOW_H
