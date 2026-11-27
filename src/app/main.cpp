#include <QApplication>
#include <QFontDatabase>
#include <QFile>
#include <QLocale>
#include <QSqlDatabase>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTemporaryDir>
#include <QTranslator>
#include <memory>

#include "widgets/widget/MainWindow.h"
#include "settings/AppPaths.h"
#include "settings/DbgCfg.h"
#include "settings/LogCfg.h"
#include "settings/SysCfg.h"
#include "widgets/widget/TableViewClipboard.h"
#include "version.hpp"

int main(int argc, char *argv[]) {
  QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
  QApplication app(argc, argv);
  const bool smokeTest = app.arguments().contains("--smoke-test");
  if (smokeTest) {
    QStandardPaths::setTestModeEnabled(true);
    // Fail the existing three-platform smoke test if bundled help is missing.
    if (!QFile::exists(QStringLiteral(":/Res/help/zh_CN/index.html")) ||
        !QFile::exists(QStringLiteral(":/Res/help/en_US/index.html")) ||
        !QFile::exists(QStringLiteral(":/Res/app_icon.png")) ||
        !QFile::exists(QStringLiteral(":/Res/lan/en_US.qm")) ||
        !QFile::exists(QStringLiteral(":/Res/lan/qtbase_zh_CN.qm")))
      return 2;
  }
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

  std::unique_ptr<QTemporaryDir> smokeData;
  if (smokeTest) {
    smokeData = std::make_unique<QTemporaryDir>();
    if (!smokeData->isValid())
      return 1;
  }
  const QString dataDirectory = smokeData ? smokeData->path() : QString();
  cfg::App::instance().setFileName(
      app::prepareDataFile("config.ini", dataDirectory));
  cfg::App::instance().createSettings<SysCfg>("System");
  cfg::App::instance().createSettings<DbgCfg>("Debug");
  cfg::App::instance().createSettings<LogCfg>("Logger");

  // Translators must outlive every window and be installed before setupUi.
  const bool english =
      cfg::App::instance().read<SysCfg>().m_language == Language::English;
  QLocale::setDefault(QLocale(english ? "en_US" : "zh_CN"));
  QTranslator translation;
  const QString catalog = english ? QStringLiteral(":/Res/lan/en_US.qm")
                                  : QStringLiteral(":/Res/lan/qtbase_zh_CN.qm");
  if (!translation.load(catalog) || !app.installTranslator(&translation)) {
    qCritical("Failed to install required application translation");
    return 3;
  }

  int result = 0;
  {
    MainWindow w(nullptr, dataDirectory);
    if (smokeTest) {
      app.processEvents();
    } else {
      w.showMaximized();
      w.offerOnboarding();
      result = app.exec();
    }
  }
  if (smokeTest)
    // Release SQLite file handles before QTemporaryDir cleans up on Windows.
    for (const auto &name : QSqlDatabase::connectionNames())
      QSqlDatabase::database(name, false).close();
  return result;
}
