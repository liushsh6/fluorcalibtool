#include <QApplication>
#include <QFontDatabase>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTranslator>

#include "widgets/widget/MainWindow.h"
#include "settings/AppPaths.h"
#include "settings/DbgCfg.h"
#include "settings/LogCfg.h"
#include "settings/SysCfg.h"
#include "widgets/widget/TableViewClipboard.h"
#include "version.hpp"

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  const bool smokeTest = app.arguments().contains("--smoke-test");
  if (smokeTest)
    QStandardPaths::setTestModeEnabled(true);
  QCoreApplication::setOrganizationName("Fluor");
  QCoreApplication::setOrganizationDomain("fluor.local");
  QCoreApplication::setApplicationName("FluorCalibTool");
  QCoreApplication::setApplicationVersion(APP_VERSION_STR);
  TableViewClipboard::install(&app);

  QApplication::setStyle(QStyleFactory::create("Fusion"));

  QFont f;
  f.setPointSize(10); // 10pt 在 Win/Ubuntu 都匀称
  f.setFamilies({
  // 西文/UI
#ifdef Q_OS_WIN
      "Segoe UI Variable", "Segoe UI",
#endif
      // 中文回退
      "Microsoft YaHei UI", "Microsoft YaHei", "DengXian",
      // 符号/Emoji 兜底
      "Segoe UI Symbol", "Segoe UI Emoji",
      // 终极兜底
      "Arial", "sans-serif"});
  QApplication::setFont(f);

  cfg::App::instance().setFileName(app::prepareDataFile("config.ini"));
  cfg::App::instance().createSettings<SysCfg>("System");
  cfg::App::instance().createSettings<DbgCfg>("Debug");
  cfg::App::instance().createSettings<LogCfg>("Logger");

  MainWindow w;
  if (smokeTest) {
    app.processEvents();
    return 0;
  }
  // w.show();
  w.showMaximized();

  return app.exec();
}
