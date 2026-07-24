#pragma once

#include <QString>

namespace app {

QString dataDirectory();
QString prepareDataFile(const QString &fileName,
                        const QString &targetDirectory = {},
                        const QString &legacyDirectory = {});

}  // namespace app
