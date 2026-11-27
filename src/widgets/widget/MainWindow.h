#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QActionGroup>
#include <QButtonGroup>
#include <QColor>
#include <QMainWindow>
#include <QPixmap>
#include <QSize>
#include <QString>
#include <vector>

#include "utils/Logger.h"
#include "widgets/page/CalibPageWgt.h"
#include "widgets/page/ItemPageWgt.h"
#include "widgets/widget/ClickableLabel.h"

#include "network/DeviceServer.h"

#include "settings/AppConfig.h"
#include "settings/DbgCfg.h"
#include "settings/LogCfg.h"
#include "settings/SysCfg.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QToolButton;
class GuideController;

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  MainWindow(QWidget *parent = nullptr, const QString &dataDirectory = {});
  ~MainWindow();
  void offerOnboarding();
  void closeEvent(QCloseEvent *e) override;

  static void logFunc(QtMsgType type, const QMessageLogContext &context,
                      const QString &msg);

private:
  void createTs();
  void createUi();
  void createSet();
  void createDb(const QString &dataDirectory);
  void createPages();
  void refreshStrip();
  void initStatusBar();
  void setupThemeMenu();
  bool goHomeForData();
  bool saveForExport();
  void openHelpDocument(const QString &section = {});
  void applyTheme(ThemeMode theme, bool initial = false);
  void notifyThemeChanged(ThemeMode theme);

private slots:
  void switchPage(int pageId);

private slots:
  void onDeviceError(DeviceServer::DeviceError err);

  void on_actionSave_triggered();
  void on_actionNet_triggered();
  void on_actionImportProject_triggered();
  void on_actionExportProject_triggered();
  void on_actionImportReagent_triggered();
  void on_actionImportQr_triggered();
  void on_actionExportReagent_triggered();
  void on_actionExportQr_triggered();
  void on_actionBackupDatabase_triggered();
  void on_actionRestoreDatabase_triggered();
  void on_actionExit_triggered();
  void on_actionUserManual_triggered();
  void on_actionGettingStarted_triggered();
  void on_actionOnboarding_triggered();
  void on_actionFAQ_triggered();
  void on_actionExportDiagnostics_triggered();
  void on_actionCheckUpdates_triggered();
  void on_actionAbout_triggered();

private:
  Ui::MainWindow *ui;
  GuideController *m_guide = nullptr;
  QString m_databasePath;
  QButtonGroup *m_navBtnGroup;
  ClickableLabel *m_netLed;

  /** @brief:   项目日志 **/
  static Logger *g_log;

  QActionGroup *m_langGroup = nullptr;
  QActionGroup *m_themeGroup = nullptr;
  ThemeMode m_currentTheme = ThemeMode::VsDark;

  struct NavEntry {
    QToolButton *button = nullptr;
    QString iconPath;
  };
  std::vector<NavEntry> m_navButtons;
};
#endif // MAINWINDOW_H
