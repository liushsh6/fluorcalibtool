#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>

#include "settings/AppPaths.h"

class AppPathsTest : public QObject {
  Q_OBJECT

private slots:
  void createsDataDirectory();
  void ignoresFileInWorkingDirectory();
  void doesNotOverwriteExistingFile();
  void returnsTargetWhenDirectoryIsUnusable();
  void returnsPathWithoutCreatingFile();
};

void AppPathsTest::createsDataDirectory() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString targetDir = QDir(root.path()).filePath("nested/data");
  const QString path = app::prepareDataFile("config.ini", targetDir);
  QCOMPARE(path, QDir(targetDir).filePath("config.ini"));
  QVERIFY(QDir(targetDir).exists());
}

void AppPathsTest::ignoresFileInWorkingDirectory() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString targetDir = QDir(root.path()).filePath("data");
  QFile workingFile(QDir(root.path()).filePath("database_v2.db"));
  QVERIFY(workingFile.open(QIODevice::WriteOnly));
  QCOMPARE(workingFile.write("working"), qint64(7));
  workingFile.close();

  const QString originalDirectory = QDir::currentPath();
  const auto restoreDirectory =
      qScopeGuard([originalDirectory] { QDir::setCurrent(originalDirectory); });
  QVERIFY(QDir::setCurrent(root.path()));

  const QString path = app::prepareDataFile("database_v2.db", targetDir);
  QCOMPARE(path, QDir(targetDir).filePath("database_v2.db"));
  QVERIFY(QDir(targetDir).exists());
  QVERIFY(!QFileInfo::exists(path));
  QVERIFY(workingFile.open(QIODevice::ReadOnly));
  QCOMPARE(workingFile.readAll(), QByteArray("working"));
}

void AppPathsTest::doesNotOverwriteExistingFile() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString targetDir = QDir(root.path()).filePath("data");
  QVERIFY(QDir().mkpath(targetDir));
  QFile existingFile(QDir(targetDir).filePath("config.ini"));
  QVERIFY(existingFile.open(QIODevice::WriteOnly));
  QCOMPARE(existingFile.write("existing"), qint64(8));
  existingFile.close();

  const QString path = app::prepareDataFile("config.ini", targetDir);
  QCOMPARE(path, existingFile.fileName());
  QFile result(path);
  QVERIFY(result.open(QIODevice::ReadOnly));
  QCOMPARE(result.readAll(), QByteArray("existing"));
}

void AppPathsTest::returnsTargetWhenDirectoryIsUnusable() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  QFile workingFile(QDir(root.path()).filePath("database_v2.db"));
  QVERIFY(workingFile.open(QIODevice::WriteOnly));
  QCOMPARE(workingFile.write("working"), qint64(7));
  workingFile.close();

  const QString unusableDirectory = QDir(root.path()).filePath("not-a-dir");
  QFile blocker(unusableDirectory);
  QVERIFY(blocker.open(QIODevice::WriteOnly));
  blocker.close();

  const QString originalDirectory = QDir::currentPath();
  const auto restoreDirectory =
      qScopeGuard([originalDirectory] { QDir::setCurrent(originalDirectory); });
  QVERIFY(QDir::setCurrent(root.path()));

  const QString path =
      app::prepareDataFile("database_v2.db", unusableDirectory);
  QCOMPARE(path, QDir(unusableDirectory).filePath("database_v2.db"));
  QVERIFY(!QFileInfo::exists(path));
  QVERIFY(workingFile.open(QIODevice::ReadOnly));
  QCOMPARE(workingFile.readAll(), QByteArray("working"));
}

void AppPathsTest::returnsPathWithoutCreatingFile() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString targetDir = QDir(root.path()).filePath("data");
  const QString path = app::prepareDataFile("missing.ini", targetDir);
  QCOMPARE(path, QDir(targetDir).filePath("missing.ini"));
  QVERIFY(!QFileInfo::exists(path));
}

QTEST_GUILESS_MAIN(AppPathsTest)
#include "AppPathsTest.moc"
