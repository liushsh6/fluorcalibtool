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
  void englishSampleTypes();
  void sampleStyleUnits();
  void sampleStyleTags();
  void labelLayout();
  void fixedQrFootprint();
};

void QrExportDlgTest::textStyles() {
  ItemPo item;
  item.name = QStringLiteral("hs-CRP/CRP");
  item.subItems.append({1, QStringLiteral("hs-CRP"), QStringLiteral("mg/L")});
  item.subItems.append({2, QStringLiteral("CRP"), QStringLiteral("mg/L")});
  item.batchNumber = QStringLiteral("0012809");
  item.sampleTypes.append({1, SampType::PeripheralBlood});
  item.sampleTypes.append({2, SampType::Serum});
  std::string error;
  const auto qr = QrCodeSrv::generateQrCode("label payload", error);
  QVERIFY2(!qr.isNull(), error.c_str());
  QrExportDlg dialog(item, qr, qr);
  auto *styles = dialog.findChild<QComboBox *>("cmbTextStyle");
  auto *temperatures = dialog.findChild<QComboBox *>("cmbTemperature");
  auto *edit = dialog.findChild<QPlainTextEdit *>("editLabelText");
  auto *save = dialog.findChild<QPushButton *>("btnSaveCalibrationWithInfo");
  QVERIFY(styles && temperatures && edit && save);
  QCOMPARE(temperatures->count(), 3);
  QCOMPARE(temperatures->currentIndex(), 0);
  QCOMPARE(temperatures->itemText(0), QStringLiteral("22±2°C"));
  QCOMPARE(temperatures->itemText(1), QStringLiteral("26±2°C"));
  QCOMPARE(temperatures->itemText(2), QStringLiteral("30±2°C"));
  QVERIFY(!temperatures->isEnabled());
  QCOMPARE(styles->count(), 3);
  QCOMPARE(styles->currentIndex(), 0);
  QCOMPARE(edit->toPlainText(), QStringLiteral("hs-CRP/CRP\n\n0012809"));
  QVERIFY(save->isEnabled());
  styles->setCurrentIndex(1);
  QVERIFY(temperatures->isEnabled());
  QCOMPARE(edit->toPlainText(), QStringLiteral("hs-CRP/CRP\n0012809\n22±2°C"));
  QVERIFY(save->isEnabled());
  temperatures->setCurrentIndex(1);
  QCOMPARE(edit->toPlainText(), QStringLiteral("hs-CRP/CRP\n0012809\n26±2°C"));
  QVERIFY(save->isEnabled());
  temperatures->setCurrentIndex(2);
  QCOMPARE(edit->toPlainText(), QStringLiteral("hs-CRP/CRP\n0012809\n30±2°C"));
  QVERIFY(save->isEnabled());
  edit->setPlainText(QStringLiteral("hs-CRP/CRP\n0012809\n20–25°C"));
  QVERIFY(save->isEnabled());
  styles->setCurrentIndex(2);
  QVERIFY(!temperatures->isEnabled());
  QCOMPARE(edit->toPlainText(),
           QStringLiteral("hs-CRP/CRP(mg/L)\n-Peripheral blood/Serum\nBatch No.:0012809"));
  QVERIFY(save->isEnabled());
  styles->setCurrentIndex(0);
  QVERIFY(!temperatures->isEnabled());
  QCOMPARE(edit->toPlainText(), QStringLiteral("hs-CRP/CRP\n\n0012809"));
  styles->setCurrentIndex(1);
  QVERIFY(temperatures->isEnabled());
  QCOMPARE(temperatures->currentIndex(), 2);
  QCOMPARE(edit->toPlainText(), QStringLiteral("hs-CRP/CRP\n0012809\n30±2°C"));
  edit->setPlainText(QString(10000, QLatin1Char('X')));
  QVERIFY(!save->isEnabled());
}

void QrExportDlgTest::englishSampleTypes() {
  const QList<QPair<SampType, QString>> expected{
      {SampType::WholeBlood, QStringLiteral("Whole blood")},
      {SampType::Serum, QStringLiteral("Serum")},
      {SampType::Plasma, QStringLiteral("Plasma")},
      {SampType::Hair, QStringLiteral("Hair")},
      {SampType::Urine, QStringLiteral("Urine")},
      {SampType::Feces, QStringLiteral("Stool")},
      {SampType::CerebrospinalFluid, QStringLiteral("Cerebrospinal fluid")},
      {SampType::JointFluid, QStringLiteral("Synovial fluid")},
      {SampType::Tears, QStringLiteral("Tear fluid")},
      {SampType::Semen, QStringLiteral("Semen")},
      {SampType::ProstateFluid, QStringLiteral("Prostatic fluid")},
      {SampType::VaginalSecretions, QStringLiteral("Vaginal discharge")},
      {SampType::Sputum, QStringLiteral("Sputum")},
      {SampType::Saliva, QStringLiteral("Saliva")},
      {SampType::SerosalFluid, QStringLiteral("Serous effusion")},
      {SampType::Secretions, QStringLiteral("Secretions")},
      {SampType::PeripheralBlood, QStringLiteral("Peripheral blood")},
      {SampType::OropharyngealSwab, QStringLiteral("Oropharyngeal swab")},
      {SampType::NasopharyngealSwab, QStringLiteral("Nasal swab")},
      {SampType::EyeNasalOralSecretions, QStringLiteral("Eye, nasal and oral secretions")},
      {SampType::AsciticFluid, QStringLiteral("Ascitic fluid")},
      {SampType::Vomitus, QStringLiteral("Vomitus")},
      {SampType::TissueEluate, QStringLiteral("Tissue eluate")},
      {SampType::ConjunctivalSecretions, QStringLiteral("Conjunctival secretions")},
      {SampType::Other, QStringLiteral("Other")},
  };
  QCOMPARE(expected.size(), EnumMappings::allSampType().size());
  for (const auto &entry : expected) {
    ItemPo item;
    item.name = QStringLiteral("Test");
    item.batchNumber = QStringLiteral("B");
    item.sampleTypes.append({1, entry.first});
    item.sampleTypes.append({2, entry.first});
    QCOMPARE(QrExportDlg::defaultText(item, QrExportDlg::TextStyle::NameSampleBatch),
             QStringLiteral("Test\n-%1\nBatch No.:B").arg(entry.second));
  }
}

void QrExportDlgTest::sampleStyleUnits() {
  ItemPo item;
  item.name = QStringLiteral("Test");
  item.batchNumber = QStringLiteral("B");
  item.sampleTypes.append({1, SampType::Serum});
  item.subItems.append({1, QStringLiteral("A"), QStringLiteral("mg/L")});
  item.subItems.append({2, QStringLiteral("B"), QStringLiteral("ng/mL")});
  item.subItems.append({3, QStringLiteral("C"), QStringLiteral("mg/L")});
  item.subItems.append({4, QStringLiteral("D"), QString()});
  using Style = QrExportDlg::TextStyle;
  QCOMPARE(QrExportDlg::defaultText(item, Style::NameSampleBatch),
           QStringLiteral("Test(mg/L/ng/mL)\n-Serum\nBatch No.:B"));
  item.subItems.clear();
  QCOMPARE(QrExportDlg::defaultText(item, Style::NameSampleBatch),
           QStringLiteral("Test\n-Serum\nBatch No.:B"));
}

void QrExportDlgTest::sampleStyleTags() {
  ItemPo item;
  item.name = QStringLiteral("CRP");
  item.batchNumber = QStringLiteral("B");
  item.subItems.append({1, QStringLiteral("CRP"), QStringLiteral("mg/L")});
  item.sampleTypes.append({1, SampType::Serum});
  RangeProfilePo first;
  first.id = -1;
  first.ranges = {{0, 10, QStringLiteral("Normal"), true, QStringLiteral("Adult")},
                  {10, 20, QStringLiteral("High"), false, QStringLiteral("Adult")},
                  {20, 30, QStringLiteral("High"), false, QString()}};
  RangeProfilePo second;
  second.id = -2;
  second.ranges = {{0, 10, QStringLiteral("Normal"), true, QStringLiteral("Child")}};
  RangeProfilePo unused;
  unused.id = -3;
  unused.ranges = {{0, 10, QStringLiteral("Normal"), true, QStringLiteral("Unused")}};
  item.rangeProfiles = {first, second, unused};
  item.bindings.append({1, 1, 1, -1});
  item.bindings.append({1, 2, 1, -2});
  using Style = QrExportDlg::TextStyle;
  QCOMPARE(QrExportDlg::defaultText(item, Style::NameSampleBatch),
           QStringLiteral("CRP(mg/L)\n-Serum\nAdult / Child\nBatch No.:B"));
  QCOMPARE(QrExportDlg::defaultText(item, Style::NameBatch),
           QStringLiteral("CRP\n\nB"));
  QCOMPARE(QrExportDlg::defaultText(item, Style::NameBatchTemperature),
           QStringLiteral("CRP\nB\n22±2°C"));
  item.bindings.clear();
  QCOMPARE(QrExportDlg::defaultText(item, Style::NameSampleBatch),
           QStringLiteral("CRP(mg/L)\n-Serum\nBatch No.:B"));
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

void QrExportDlgTest::fixedQrFootprint() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const int side = qRound(35.0 * 600 / 25.4);
  const int inset = qRound(2.5 * 600 / 25.4);
  for (int length : {20, 100, 500, 1000, 2000}) {
    const std::string payload(size_t(length), 'a');
    std::string error;
    const auto qr = QrCodeSrv::generateQrCode(payload, error);
    QVERIFY2(!qr.isNull(), error.c_str());
    const auto image = QrExportDlg::renderLabel(qr, QString());
    QVERIFY(!image.isNull());
    // Recover the source module count from the first finder pattern.
    int top = 0;
    while (top < qr.height()) {
      bool black = false;
      for (int x = 0; x < qr.width(); ++x)
        if (qGray(qr.pixel(x, top)) < 128) { black = true; break; }
      if (black) break;
      ++top;
    }
    QVERIFY(top < qr.height());
    int left = 0;
    while (left < qr.width() && qGray(qr.pixel(left, top)) >= 128)
      ++left;
    int run = 0;
    while (left + run < qr.width() && qGray(qr.pixel(left + run, top)) < 128)
      ++run;
    QVERIFY(run > 0 && run % 7 == 0);
    const int module = run / 7;
    // Find the source symbol width across all rows (top-right finder
    // guarantees the rightmost module is black on the first row).
    int right = qr.width() - 1;
    while (right > left && qGray(qr.pixel(right, top)) >= 128)
      --right;
    const int modules = (right - left + 1) / module;
    QVERIFY(modules >= 21);
    const auto edge = [side, modules](int i) {
      return qRound(double(i) * side / (modules + 8));
    };
    // The four-module quiet zone and finder boundaries must be calculated
    // from the exact 827-pixel footprint, not a truncated integer scale.
    const int first = inset + edge(4);
    const int last = inset + edge(modules + 4) - 1;
    QCOMPARE(image.pixel(first, first), qRgb(0, 0, 0));
    QCOMPARE(image.pixel(first - 1, first), qRgb(255, 255, 255));
    QCOMPARE(image.pixel(last, first), qRgb(0, 0, 0));
    QCOMPARE(image.pixel(last + 1, first), qRgb(255, 255, 255));
    const auto path = dir.filePath(QStringLiteral("fixed.png"));
    QVERIFY(image.save(path, "PNG"));
    const auto decoded = QrCodeSrv::decodeQrImageFile(path);
    QVERIFY(decoded.has_value());
    QCOMPARE(QString::fromStdString(*decoded), QString::fromStdString(payload));
  }
}

QTEST_MAIN(QrExportDlgTest)
#include "QrExportDlgTest.moc"
