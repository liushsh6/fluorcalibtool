#include "AppPaths.h"

#include <QDir>
#include <QStandardPaths>
#include <QDebug>

namespace app {

QString dataDirectory() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString prepareDataFile(const QString &fileName,
                        const QString &targetDirectory) {
  const QString dataRoot =
      targetDirectory.isEmpty() ? dataDirectory() : targetDirectory;
  const QString targetPath = QDir(dataRoot).filePath(fileName);

  if (!QDir().mkpath(dataRoot))
    qWarning() << "Unable to create application data directory:" << dataRoot;
  return targetPath;
}

} // namespace app
