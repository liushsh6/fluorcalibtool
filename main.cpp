#include <QApplication>

#include "MainWindow.h"
// #include "Public/Utils/Logger.h"

static void messageHandler(QtMsgType type, const QMessageLogContext& context,
                           const QString& msg) {
  // Logger::instance()(type, context, msg);  // 调用单例的仿函数
}

int main(int argc, char* argv[]) {
  QApplication a(argc, argv);

  // qInstallMessageHandler(messageHandler);

  MainWindow w;
  w.show();
  // w.showMaximized();
  return a.exec();
}
