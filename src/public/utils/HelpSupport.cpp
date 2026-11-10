#include "HelpSupport.h"

#include <QCoreApplication>
#include <QDataStream>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QDir>
#include <QVector>
#include <limits>
#include <utility>
#include <zlib.h>

namespace help {
namespace {

struct ZipEntry {
  QByteArray name;
  QByteArray data;
  quint32 crc = 0;
  quint32 offset = 0;
};

bool setError(QString *error, const QString &message) {
  if (error)
    *error = message;
  return false;
}

bool writeZip(const QString &path, QVector<ZipEntry> entries,
              QString *error) {
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly))
    return setError(error, file.errorString());

  QDataStream stream(&file);
  stream.setByteOrder(QDataStream::LittleEndian);
  for (auto &entry : entries) {
    if (entry.name.size() > std::numeric_limits<quint16>::max() ||
        entry.data.size() > std::numeric_limits<quint32>::max() ||
        file.pos() > std::numeric_limits<quint32>::max())
      return setError(error, QStringLiteral("ZIP entry is too large"));

    entry.offset = quint32(file.pos());
    entry.crc = quint32(::crc32(0L, Z_NULL, 0));
    entry.crc = quint32(::crc32(entry.crc,
                               reinterpret_cast<const Bytef *>(entry.data.constData()),
                               uInt(entry.data.size())));

    stream << quint32(0x04034b50) << quint16(20) << quint16(0x0800)
           << quint16(0) << quint16(0) << quint16(0) << entry.crc
           << quint32(entry.data.size()) << quint32(entry.data.size())
           << quint16(entry.name.size()) << quint16(0);
    if (file.write(entry.name) != entry.name.size() ||
        file.write(entry.data) != entry.data.size())
      return setError(error, file.errorString());
  }

  if (file.pos() > std::numeric_limits<quint32>::max())
    return setError(error, QStringLiteral("ZIP archive is too large"));
  const quint32 centralOffset = quint32(file.pos());

  for (const auto &entry : entries) {
    stream << quint32(0x02014b50) << quint16(20) << quint16(20)
           << quint16(0x0800) << quint16(0) << quint16(0) << quint16(0)
           << entry.crc << quint32(entry.data.size())
           << quint32(entry.data.size()) << quint16(entry.name.size())
           << quint16(0) << quint16(0) << quint16(0) << quint16(0)
           << quint32(0) << entry.offset;
    if (file.write(entry.name) != entry.name.size())
      return setError(error, file.errorString());
  }

  if (file.pos() > std::numeric_limits<quint32>::max())
    return setError(error, QStringLiteral("ZIP archive is too large"));
  const quint32 centralSize = quint32(file.pos()) - centralOffset;
  if (entries.size() > std::numeric_limits<quint16>::max())
    return setError(error, QStringLiteral("Too many ZIP entries"));

  stream << quint32(0x06054b50) << quint16(0) << quint16(0)
         << quint16(entries.size()) << quint16(entries.size())
         << centralSize << centralOffset << quint16(0);
  if (stream.status() != QDataStream::Ok || !file.commit())
    return setError(error, file.errorString());
  return true;
}

} // namespace

bool createDiagnosticZip(const QString &path, QString *error) {
  const QDir logDir(QDir(QStandardPaths::writableLocation(
                            QStandardPaths::AppLocalDataLocation))
                        .filePath(QStringLiteral("logs")));
  const QStringList names =
      logDir.entryList(QDir::Files | QDir::NoSymLinks, QDir::Name);
  static const QRegularExpression rotatedName(
      QStringLiteral("^[0-9]{8}_[0-9]{6}(?:_[0-9]{4})?\\.log$"));
  constexpr qint64 kMaxArchiveLogBytes = 32 * 1024 * 1024;
  qint64 totalLogBytes = 0;
  int logFiles = 0;
  QVector<ZipEntry> entries;
  const QByteArray instructions =
      "FluorCalibTool diagnostic archive\n"
      "Contains application version, generic OS information and runtime logs.\n"
      "It does NOT contain the reagent database or application configuration.\n"
      "Review logs/ files before sharing. The archive is never uploaded automatically.\n";
  entries.push_back({"README.txt", instructions});

  for (const auto &name : names) {
    if (name != QStringLiteral("now.log") &&
        !rotatedName.match(name).hasMatch())
      continue;
    QFile source(logDir.filePath(name));
    if (!source.open(QIODevice::ReadOnly))
      return setError(error, QStringLiteral("Cannot read runtime log %1: %2")
                                 .arg(name, source.errorString()));
    if (source.size() > kMaxArchiveLogBytes - totalLogBytes)
      return setError(error, QStringLiteral("Runtime logs exceed 32 MiB"));
    const QByteArray data = source.readAll();
    if (source.error() != QFile::NoError)
      return setError(error, QStringLiteral("Cannot read runtime log %1: %2")
                                 .arg(name, source.errorString()));
    if (data.size() > kMaxArchiveLogBytes - totalLogBytes)
      return setError(error, QStringLiteral("Runtime logs exceed 32 MiB"));
    if (data.isEmpty())
      continue;
    entries.push_back({(QStringLiteral("logs/") + name).toUtf8(), data});
    totalLogBytes += data.size();
    ++logFiles;
  }
  if (logFiles == 0)
    return setError(error, QStringLiteral("No runtime logs available to export"));

  const QJsonObject summary{
      {QStringLiteral("application"), QCoreApplication::applicationName()},
      {QStringLiteral("version"), QCoreApplication::applicationVersion()},
      {QStringLiteral("createdUtc"),
       QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
      {QStringLiteral("operatingSystem"), QSysInfo::prettyProductName()},
      {QStringLiteral("cpuArchitecture"), QSysInfo::currentCpuArchitecture()},
      {QStringLiteral("qtVersion"), QString::fromLatin1(qVersion())},
      {QStringLiteral("logsIncluded"), true},
      {QStringLiteral("logFiles"), logFiles},
      {QStringLiteral("logBytes"), double(totalLogBytes)}};
  entries.push_back(
      {"diagnostics.json", QJsonDocument(summary).toJson(QJsonDocument::Indented)});
  return writeZip(path, std::move(entries), error);
}

bool parseUpdateManifest(const QByteArray &json, const QString &platformKey,
                         UpdateInfo *result, QString *error) {
  if (!result)
    return setError(error, QStringLiteral("Missing update result"));
  if (json.size() > 64 * 1024)
    return setError(error, QStringLiteral("Update manifest is too large"));

  QJsonParseError parseError;
  const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
  if (parseError.error != QJsonParseError::NoError || !doc.isObject())
    return setError(error, QStringLiteral("Invalid update manifest JSON"));

  const QJsonObject object = doc.object();
  const QString version = object.value(QStringLiteral("version")).toString();
  static const QRegularExpression versionPattern(
      QStringLiteral("^[0-9]+(?:\\.[0-9]+){1,3}$"));
  if (!versionPattern.match(version).hasMatch())
    return setError(error, QStringLiteral("Invalid release version"));

  const QVersionNumber parsedVersion = QVersionNumber::fromString(version);
  const QJsonObject downloads =
      object.value(QStringLiteral("downloads")).toObject();
  const QUrl downloadUrl(
      downloads.value(platformKey).toString());
  if (!downloadUrl.isValid() || downloadUrl.scheme() != QStringLiteral("https") ||
      downloadUrl.host().isEmpty() || !downloadUrl.userInfo().isEmpty())
    return setError(error, QStringLiteral("Missing or insecure download URL"));

  result->version = parsedVersion;
  result->notes = object.value(QStringLiteral("notes")).toString().left(5000);
  result->downloadUrl = downloadUrl;
  return true;
}

} // namespace help
