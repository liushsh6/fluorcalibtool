#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include "public/qrcode/QrCodeSrv.h"

class QrCodeSrvTest : public QObject {
  Q_OBJECT

private slots:
  void generatedImagesKeepTheirOwnPayload();
  void generationReportsInvalidInput_data();
  void generationReportsInvalidInput();
  void fileAdapterClearsOldErrorOnSuccess();
  void fileAdapterReportsSaveFailure();
  void fileAdapterReportsEncodingFailure();
};

void QrCodeSrvTest::generatedImagesKeepTheirOwnPayload() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  std::string error = "previous failure";
  const QImage first =
      QrCodeSrv::generateQrCode("first independent payload", error);
  QVERIFY2(!first.isNull(), error.c_str());
  QVERIFY(error.empty());

  const QImage second =
      QrCodeSrv::generateQrCode("second independent payload", error);
  QVERIFY2(!second.isNull(), error.c_str());
  QVERIFY(error.empty());

  const QString firstPath = directory.filePath("first.png");
  const QString secondPath = directory.filePath("second.png");
  QVERIFY(first.save(firstPath, "PNG"));
  QVERIFY(second.save(secondPath, "PNG"));

  const auto firstDecoded = QrCodeSrv::decodeQrImageFile(firstPath);
  QVERIFY(firstDecoded.has_value());
  QCOMPARE(QString::fromStdString(*firstDecoded),
           QString("first independent payload"));
  const auto secondDecoded = QrCodeSrv::decodeQrImageFile(secondPath);
  QVERIFY(secondDecoded.has_value());
  QCOMPARE(QString::fromStdString(*secondDecoded),
           QString("second independent payload"));
}

void QrCodeSrvTest::generationReportsInvalidInput_data() {
  QTest::addColumn<QString>("input");
  QTest::newRow("empty") << QString();
  QTest::newRow("too large") << QString(5000, QLatin1Char('X'));
}

void QrCodeSrvTest::generationReportsInvalidInput() {
  QFETCH(QString, input);
  std::string error;

  const QImage image = QrCodeSrv::generateQrCode(input.toStdString(), error);

  QVERIFY(image.isNull());
  QVERIFY(!error.empty());
}

void QrCodeSrvTest::fileAdapterClearsOldErrorOnSuccess() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const QString path = directory.filePath("code.png");
  std::string error = "previous failure";

  QCOMPARE(
      QrCodeSrv::writeQrCode("file adapter payload", path.toStdString(), error),
      0);
  QVERIFY(error.empty());

  const auto decoded = QrCodeSrv::decodeQrImageFile(path);
  QVERIFY(decoded.has_value());
  QCOMPARE(QString::fromStdString(*decoded), QString("file adapter payload"));
}

void QrCodeSrvTest::fileAdapterReportsSaveFailure() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const QString path = directory.filePath("missing/code.png");
  std::string error;

  QCOMPARE(
      QrCodeSrv::writeQrCode("file adapter payload", path.toStdString(), error),
      -1);
  QVERIFY(!error.empty());
}

void QrCodeSrvTest::fileAdapterReportsEncodingFailure() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const QString path = directory.filePath("code.png");
  std::string error;

  QCOMPARE(QrCodeSrv::writeQrCode("", path.toStdString(), error), -1);
  QVERIFY(!error.empty());
  QVERIFY(!QFileInfo::exists(path));
}

QTEST_GUILESS_MAIN(QrCodeSrvTest)
#include "QrCodeSrvTest.moc"
