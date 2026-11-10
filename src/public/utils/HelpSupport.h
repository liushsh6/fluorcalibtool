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

// Diagnostic archives always include available runtime logs. Missing or unreadable
// logs cause an error rather than producing a misleading partial archive.
bool createDiagnosticZip(const QString &path, QString *error);

bool parseUpdateManifest(const QByteArray &json, const QString &platformKey,
                         UpdateInfo *result, QString *error);

} // namespace help
