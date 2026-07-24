#include "AppPaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QDebug>

namespace app {

QString dataDirectory() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString prepareDataFile(const QString &fileName, const QString &targetDirectory,
                        const QString &legacyDirectory) {
  const QString dataRoot =
      targetDirectory.isEmpty() ? dataDirectory() : targetDirectory;
  const QString oldRoot =
      legacyDirectory.isEmpty() ? QDir::currentPath() : legacyDirectory;
  const QString targetPath = QDir(dataRoot).filePath(fileName);
  const QString legacyPath = QDir(oldRoot).filePath(fileName);

  if (!QDir().mkpath(dataRoot)) {
    qWarning() << "Unable to create application data directory:" << dataRoot;
    return QFileInfo::exists(legacyPath) ? legacyPath : targetPath;
  }

  if (QFileInfo::exists(targetPath)) return targetPath;

  if (QFileInfo::exists(legacyPath) && !QFile::copy(legacyPath, targetPath)) {
    qWarning() << "Unable to migrate" << legacyPath << "to" << targetPath;
    return legacyPath;
  }
  return targetPath;
}

}  // namespace app
