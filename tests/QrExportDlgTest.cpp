#include <QComboBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtTest>

#include "database/show/EnumMappings.h"
#include "public/qrcode/QrCodeSrv.h"
#include "widgets/dialog/QrExportDlg.h"

class QrExportDlgTest : public QObject {
  Q_OBJECT

private slots:
  void textStyles();
  void labelLayout();
};

void QrExportDlgTest::textStyles() {
  ItemPo item;
  item.name = QStringLiteral("hs-CRP/CRP");
  item.batchNumber = QStringLiteral("0012809");
  item.sampleTypes.append({1, SampType::PeripheralBlood});
  item.sampleTypes.append({2, SampType::Serum});
  std::string error;
  const auto qr = QrCodeSrv::generateQrCode("label payload", error);
  QVERIFY2(!qr.isNull(), error.c_str());
  QrExportDlg dialog(item, qr, qr);
  auto *styles = dialog.findChild<QComboBox *>("cmbTextStyle");
  auto *edit = dialog.findChild<QPlainTextEdit *>("editLabelText");
  auto *save = dialog.findChild<QPushButton *>("btnSaveCalibrationWithInfo");
  QVERIFY(styles && edit && save);
  QCOMPARE(styles->count(), 3);
  QCOMPARE(styles->currentIndex(), 0);
  QCOMPARE(edit->toPlainText(), QStringLiteral("hs-CRP/CRP\n\n0012809"));
  QVERIFY(save->isEnabled());
  styles->setCurrentIndex(1);
  QCOMPARE(edit->toPlainText(), QStringLiteral("hs-CRP/CRP\n0012809\n22±2°C"));
  QVERIFY(save->isEnabled());
  edit->setPlainText(QStringLiteral("hs-CRP/CRP\n0012809\n20–25°C"));
  QVERIFY(save->isEnabled());
  styles->setCurrentIndex(2);
  QCOMPARE(edit->toPlainText(),
           QStringLiteral("hs-CRP/CRP\n-%1/%2\nBatch No.:0012809")
               .arg(EnumMappings::toText(SampType::PeripheralBlood),
                    EnumMappings::toText(SampType::Serum)));
  QVERIFY(save->isEnabled());
  edit->setPlainText(QString(10000, QLatin1Char('X')));
  QVERIFY(!save->isEnabled());
}

void QrExportDlgTest::labelLayout() {
  ItemPo item;
  item.name = QStringLiteral("HbA1c");
  item.batchNumber = QStringLiteral("0012809");
  std::string error;
  const auto qr = QrCodeSrv::generateQrCode("label layout payload", error);
  QVERIFY2(!qr.isNull(), error.c_str());
  using Style = QrExportDlg::TextStyle;
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QImage first;
  for (const auto style : {Style::NameBatch, Style::NameBatchTemperature,
                           Style::NameSampleBatch}) {
    bool fits = false;
    const auto image = QrExportDlg::renderLabel(
        qr, QrExportDlg::defaultText(item, style), &fits);
    QVERIFY(fits);
    QCOMPARE(image.size(), QSize(1890, 945));
    QCOMPARE(image.dotsPerMeterX(), 23622);
    QCOMPARE(image.dotsPerMeterY(), 23622);
    const auto left = image.copy(0, 0, 945, 945);
    if (first.isNull())
      first = left;
    else
      QVERIFY(first == left);
    // No printed borders or guides outside the two 35 mm content regions.
    for (int y = 0; y < image.height(); ++y) {
      QCOMPARE(image.pixel(0, y), qRgb(255, 255, 255));
      QCOMPARE(image.pixel(945, y), qRgb(255, 255, 255));
      QCOMPARE(image.pixel(image.width() - 1, y), qRgb(255, 255, 255));
    }
    const auto path = dir.filePath(QStringLiteral("label.png"));
    QVERIFY(image.save(path, "PNG"));
    const auto decoded = QrCodeSrv::decodeQrImageFile(path);
    QVERIFY(decoded.has_value());
    QCOMPARE(QString::fromStdString(*decoded), QStringLiteral("label layout payload"));
  }
}

QTEST_MAIN(QrExportDlgTest)
#include "QrExportDlgTest.moc"
