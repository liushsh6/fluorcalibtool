#include <QtTest>

#include <QCoreApplication>
#include <QFile>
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
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QCoreApplication::setApplicationName(QStringLiteral("FluorCalibTool"));
  QCoreApplication::setApplicationVersion(QStringLiteral("4.0.2"));
  const QString path = dir.filePath(QStringLiteral("diagnostics.zip"));
  QString error;
  QVERIFY2(help::createDiagnosticZip(path, false, &error), qPrintable(error));

  QFile archive(path);
  QVERIFY(archive.open(QIODevice::ReadOnly));
  const QByteArray bytes = archive.readAll();
  QVERIFY(bytes.startsWith(QByteArray::fromHex("504b0304")));
  QVERIFY(bytes.contains("diagnostics.json"));
  QVERIFY(bytes.contains("README.txt"));
  QVERIFY(!bytes.contains("database_v2.db"));
  QVERIFY(!bytes.contains("config.ini"));
  QVERIFY(!bytes.contains("logs/now.log"));
  QVERIFY(bytes.contains(QByteArray::fromHex("504b0506")));
}

QTEST_GUILESS_MAIN(HelpSupportTest)
#include "HelpSupportTest.moc"
