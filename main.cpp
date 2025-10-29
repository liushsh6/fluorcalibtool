#include <QApplication>

#include "MainWindow.h"
#include "Settings/DbgCfg.h"
#include "Settings/LogCfg.h"
#include "Settings/SysCfg.h"

#include "Public/Widgets/AppWideDelegateInstaller.hpp"

static QTranslator *installStartupTranslator(QApplication &app) {
  auto *translator = new QTranslator(&app); // 保持全程有效

  auto lang = cfg::App::instance().read<SysCfg>().m_language;

  bool ok = false;
  if (lang == Language::Chinese) {
    ok = translator->load("");
  } else if (lang == Language::English) {
    ok = translator->load(":/Res/lan/en_US.qm");
  } else if (lang == Language::Spanish) {
    ok = translator->load(":/Res/lan/es_ES.qm");
  }
  if (ok)
    app.installTranslator(translator);
  else {
    delete translator;
    translator = nullptr;
  }
  return translator;
}

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);

  cfg::App::instance().setFileName("config.ini");
  cfg::App::instance().createSettings<SysCfg>("System");
  cfg::App::instance().createSettings<DbgCfg>("Debug");
  cfg::App::instance().createSettings<LogCfg>("Logger");

  QTranslator *bootTranslator = installStartupTranslator(app);
  Q_UNUSED(bootTranslator);

  static AppWideDelegateInstaller _roundedInstaller(nullptr, 4, 2, 25);

  MainWindow w;
  w.show();
  // w.showMaximized();

  return app.exec();
}
