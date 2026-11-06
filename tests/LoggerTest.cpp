#include "public/utils/Logger.h"

#include <QCoreApplication>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>

int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  QCoreApplication::setOrganizationName("FluorTests");
  QCoreApplication::setApplicationName(QUuid::createUuid().toString());
  const QString originalDirectory = QDir::currentPath();
  QTemporaryDir workingDirectory;
  if (!workingDirectory.isValid() || !QDir::setCurrent(workingDirectory.path()))
    return 1;
  // A file blocks creation of a logs directory, regardless of user privileges.
  QFile blockedWorkingLog("logs");
  if (!blockedWorkingLog.open(QIODevice::WriteOnly))
    return 2;
  blockedWorkingLog.close();

  const QString data =
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
  const QString logPath = data + "/logs/now.log";
  const bool blocked = app.arguments().contains("--blocked");
  if (blocked && !QDir().mkpath(logPath))
    return 3;
  {
    Logger logger;
    logger(QtInfoMsg, "startup");
    if (blocked) {
      // A failed open must be harmless and a subsequent write must recover.
      if (!QDir().rmdir(logPath))
        return 4;
      logger(QtInfoMsg, "recovered");
    }
    logger.setReopenLineSize(1);
    logger(QtInfoMsg, "reopened");
    logger.setMaxLineSize(1);
    logger(QtInfoMsg, "rotated");
    logger(QtInfoMsg, "after rotation");
  }
  QDir logs(data + "/logs");
  QByteArray content;
  for (const QString &name : logs.entryList(QDir::Files)) {
    QFile file(logs.filePath(name));
    if (file.open(QIODevice::ReadOnly))
      content += file.readAll();
  }
  const bool ok = content.contains(blocked ? "recovered" : "startup") &&
                  content.contains("reopened") && content.contains("rotated") &&
                  content.contains("after rotation");
  QDir(data).removeRecursively();
  QDir::setCurrent(originalDirectory);
  return ok ? 0 : 5;
}
