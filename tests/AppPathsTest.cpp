#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "settings/AppPaths.h"

class AppPathsTest : public QObject {
  Q_OBJECT

 private slots:
  void createsDataDirectory();
  void migratesLegacyFile();
  void doesNotOverwriteExistingFile();
  void fallsBackToLegacyFileWhenTargetIsUnusable();
  void returnsTargetWhenLegacyFileIsMissing();
};

void AppPathsTest::createsDataDirectory() {
  QTemporaryDir root;
  const QString targetDir = QDir(root.path()).filePath("nested/data");
  const QString path =
      app::prepareDataFile("config.ini", targetDir, root.path());
  QCOMPARE(path, QDir(targetDir).filePath("config.ini"));
  QVERIFY(QDir(targetDir).exists());
}

void AppPathsTest::migratesLegacyFile() {
  QTemporaryDir root;
  const QString legacyDir = QDir(root.path()).filePath("legacy");
  const QString targetDir = QDir(root.path()).filePath("data");
  QVERIFY(QDir().mkpath(legacyDir));
  QFile oldFile(QDir(legacyDir).filePath("database.db"));
  QVERIFY(oldFile.open(QIODevice::WriteOnly));
  QCOMPARE(oldFile.write("legacy"), qint64(6));
  oldFile.close();

  const QString path =
      app::prepareDataFile("database.db", targetDir, legacyDir);
  QFile migrated(path);
  QVERIFY(migrated.open(QIODevice::ReadOnly));
  QCOMPARE(migrated.readAll(), QByteArray("legacy"));
}

void AppPathsTest::doesNotOverwriteExistingFile() {
  QTemporaryDir root;
  const QString legacyDir = QDir(root.path()).filePath("legacy");
  const QString targetDir = QDir(root.path()).filePath("data");
  QVERIFY(QDir().mkpath(legacyDir));
  QVERIFY(QDir().mkpath(targetDir));
  QFile oldFile(QDir(legacyDir).filePath("config.ini"));
  QVERIFY(oldFile.open(QIODevice::WriteOnly));
  oldFile.write("old");
  oldFile.close();
  QFile newFile(QDir(targetDir).filePath("config.ini"));
  QVERIFY(newFile.open(QIODevice::WriteOnly));
  newFile.write("new");
  newFile.close();

  const QString path =
      app::prepareDataFile("config.ini", targetDir, legacyDir);
  QFile result(path);
  QVERIFY(result.open(QIODevice::ReadOnly));
  QCOMPARE(result.readAll(), QByteArray("new"));
}

void AppPathsTest::fallsBackToLegacyFileWhenTargetIsUnusable() {
  QTemporaryDir root;
  const QString legacyPath = QDir(root.path()).filePath("database.db");
  QFile legacyFile(legacyPath);
  QVERIFY(legacyFile.open(QIODevice::WriteOnly));
  legacyFile.write("legacy");
  legacyFile.close();

  const QString unusableDirectory = QDir(root.path()).filePath("not-a-dir");
  QFile blocker(unusableDirectory);
  QVERIFY(blocker.open(QIODevice::WriteOnly));
  blocker.close();

  QCOMPARE(app::prepareDataFile("database.db", unusableDirectory, root.path()),
           legacyPath);
}

void AppPathsTest::returnsTargetWhenLegacyFileIsMissing() {
  QTemporaryDir root;
  const QString targetDir = QDir(root.path()).filePath("data");
  const QString path =
      app::prepareDataFile("missing.ini", targetDir, root.path());
  QCOMPARE(path, QDir(targetDir).filePath("missing.ini"));
  QVERIFY(!QFileInfo::exists(path));
}

QTEST_GUILESS_MAIN(AppPathsTest)
#include "AppPathsTest.moc"
