#include <QtTest>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "public/utils/HelpSupport.h"

class HelpSupportTest : public QObject {
  Q_OBJECT

private slots:
  void validManifest();
  void rejectsInvalidManifests();
  void createsSafeZip();
  void refusesToExportWithoutLogs();
};

void HelpSupportTest::validManifest() {
  const QByteArray json = R"({
    "version": "4.0.3",
    "notes": "Maintenance release",
    "downloads": {
      "windows": "https://downloads.example.org/FluorCalibTool-4.0.3.exe",
      "macos": "https://downloads.example.org/FluorCalibTool-4.0.3.dmg",
      "linux": "https://downloads.example.org/FluorCalibTool-4.0.3.deb"
    }
  })";
  help::UpdateInfo info;
  QString error;
  QVERIFY2(help::parseUpdateManifest(json, QStringLiteral("macos"),
                                     &info, &error), qPrintable(error));
  QCOMPARE(info.version.toString(), QStringLiteral("4.0.3"));
  QCOMPARE(info.downloadUrl.scheme(), QStringLiteral("https"));
  QCOMPARE(QVersionNumber::compare(info.version,
                                   QVersionNumber(4, 0, 2)), 1);
}

void HelpSupportTest::rejectsInvalidManifests() {
  const QList<QByteArray> invalid = {
      QByteArrayLiteral("{}"),
      QByteArrayLiteral("not json"),
      QByteArrayLiteral(R"({"version":"4.0.3-beta","downloads":{"linux":"https://example.org/app.deb"}})"),
      QByteArrayLiteral(R"({"version":"4.0.3","downloads":{"linux":"http://example.org/app.deb"}})"),
      QByteArrayLiteral(R"({"version":"4.0.3","downloads":{"windows":"https://example.org/app.exe"}})")};
  for (const auto &manifest : invalid) {
    help::UpdateInfo info;
    QString error;
    QVERIFY(!help::parseUpdateManifest(manifest, QStringLiteral("linux"),
                                       &info, &error));
    QVERIFY(!error.isEmpty());
  }
}

void HelpSupportTest::createsSafeZip() {
  QStandardPaths::setTestModeEnabled(true);
  QCoreApplication::setOrganizationName(QStringLiteral("FluorTest"));
  QCoreApplication::setApplicationName(
      QStringLiteral("FluorCalibToolHelpSupportTest"));
  QCoreApplication::setApplicationVersion(QStringLiteral("4.0.2"));

  const QDir logDir(QDir(QStandardPaths::writableLocation(
                            QStandardPaths::AppLocalDataLocation))
                        .filePath(QStringLiteral("logs")));
  QVERIFY(QDir().mkpath(logDir.path()));
  auto writeLog = [&](const QString &name, const QByteArray &contents) {
    QFile file(logDir.filePath(name));
    if (!file.open(QIODevice::WriteOnly))
      return false;
    return file.write(contents) == contents.size();
  };
  QVERIFY(writeLog(QStringLiteral("now.log"), "current runtime log"));
  QVERIFY(writeLog(QStringLiteral("20261110_102030.log"), "rotated runtime log"));
  QVERIFY(writeLog(QStringLiteral("20261110_102030_0001.log"),
                   "same second runtime log"));
  QVERIFY(writeLog(QStringLiteral("unrelated.log"), "must not be exported"));

  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("diagnostics.zip"));
  QString error;
  QVERIFY2(help::createDiagnosticZip(path, &error), qPrintable(error));

  QFile archive(path);
  QVERIFY(archive.open(QIODevice::ReadOnly));
  const QByteArray bytes = archive.readAll();
  QVERIFY(bytes.startsWith(QByteArray::fromHex("504b0304")));
  QVERIFY(bytes.contains("diagnostics.json"));
  QVERIFY(bytes.contains("README.txt"));
  QVERIFY(bytes.contains("logs/now.log"));
  QVERIFY(bytes.contains("current runtime log"));
  QVERIFY(bytes.contains("logs/20261110_102030.log"));
  QVERIFY(bytes.contains("rotated runtime log"));
  QVERIFY(bytes.contains("logs/20261110_102030_0001.log"));
  QVERIFY(bytes.contains("same second runtime log"));
  QVERIFY(bytes.contains(QByteArrayLiteral(R"("logsIncluded": true)")));
  QVERIFY(bytes.contains(QByteArrayLiteral(R"("logFiles": 3)")));
  QVERIFY(!bytes.contains("unrelated.log"));
  QVERIFY(!bytes.contains("database_v2.db"));
  QVERIFY(!bytes.contains("config.ini"));
  QVERIFY(bytes.contains(QByteArray::fromHex("504b0506")));
  QVERIFY(QDir(logDir.path()).removeRecursively());
}

void HelpSupportTest::refusesToExportWithoutLogs() {
  QCoreApplication::setApplicationName(
      QStringLiteral("FluorCalibToolHelpSupportMissingLogsTest"));
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("diagnostics.zip"));
  QString error;
  QVERIFY(!help::createDiagnosticZip(path, &error));
  QVERIFY(error.contains(QStringLiteral("No runtime logs")));
  QVERIFY(!QFileInfo::exists(path));
}

QTEST_GUILESS_MAIN(HelpSupportTest)
#include "HelpSupportTest.moc"
