#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>
#include <QVersionNumber>

namespace help {

struct UpdateInfo {
  QVersionNumber version;
  QString notes;
  QUrl downloadUrl;
};

// Only non-identifying system information is included by default.
// Logs require a separate, explicit user opt-in.
bool createDiagnosticZip(const QString &path, bool includeLogs, QString *error);

bool parseUpdateManifest(const QByteArray &json, const QString &platformKey,
                         UpdateInfo *result, QString *error);

} // namespace help
