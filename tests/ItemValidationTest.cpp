#include "database/item/ItemValidation.h"
#include "database/calibfit/core/ItemLimits.hpp"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/codec/ItemPackageCodec.h"
#include "database/codec/ItemProtoMapper.h"
#include "database/po/ItemPo.h"
#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>
#include <limits>

namespace {
ItemPo fixture() {
  ItemPo d;
  d.id = -1;
  d.subItems = {SubItemPo{-2}};
  d.sampleTypes = {SampTypePo{-3}};
  FittingPo curve;
  curve.id = -4;
  curve.name = "curve";
  calibfit::Coefficients c{};
  c.scalar_count = 2;
  c.scalars[0] = 2;
  c.scalars[1] = 3;
  curve.coefficients = c;
  d.curves = {curve};
  RangePo range;
  range.minValue = 0;
  range.maxValue = 100;
  range.label = QStringLiteral("normal");
  range.isNormal = true;
  RangeProfilePo profile;
  profile.id = -5;
  profile.name = QStringLiteral("normal");
  profile.ranges = {range};
  d.rangeProfiles = {profile};
  return d;
}
struct EnumField {
  const char *path;
  qint64 &(*value)(ItemPo &);
  qint64 last;
  qint64 first = 0;
  qint64 wrap = qint64(1) << 32;
};
const EnumField enumFields[] = {
    {"deviceType", [](ItemPo &d) -> qint64 & { return d.deviceType; },
     qint64(DeviceType::DT_Animal)},
    {"peakAlgor", [](ItemPo &d) -> qint64 & { return d.peakAlgor; },
     qint64(PeakAlgor::PCM_HighestSumMinusBaseline)},
    {"topPeakType", [](ItemPo &d) -> qint64 & { return d.topPeakType; },
     qint64(PeakType::PT_T5)},
    {"bottomPeakType", [](ItemPo &d) -> qint64 & { return d.bottomPeakType; },
     qint64(PeakType::PT_T5)},
    {"subItems[0].p1", [](ItemPo &d) -> qint64 & { return d.subItems[0].p1; },
     qint64(PeakType::PT_T5)},
    {"subItems[0].p2", [](ItemPo &d) -> qint64 & { return d.subItems[0].p2; },
     qint64(PeakType::PT_T5)},
    {"subItems[0].p3", [](ItemPo &d) -> qint64 & { return d.subItems[0].p3; },
     qint64(PeakType::PT_T5)},
    {"subItems[0].formulaType",
     [](ItemPo &d) -> qint64 & { return d.subItems[0].formulaType; },
     qint64(FormulaType::P1OverP2OverP3), 0, 256},
    {"sampleTypes[0].sampleType",
     [](ItemPo &d) -> qint64 & { return d.sampleTypes[0].sampleType; },
     qint64(SampType::Other)},
    {"peaks[0].peakType",
     [](ItemPo &d) -> qint64 & { return d.peaks[0].peakType; },
     qint64(PeakType::PT_T5)},
    {"curves[0].method",
     [](ItemPo &d) -> qint64 & { return d.curves[0].method; },
     qint64(calibfit::FittingAlgo::Poly),
     qint64(calibfit::FittingAlgo::Linear)},
};
void invalidEnumData() {
  QTest::addColumn<int>("field");
  QTest::addColumn<qint64>("value");
  for (int field = 0; field < int(sizeof(enumFields) / sizeof(*enumFields));
       ++field) {
    const auto &entry = enumFields[field];
    const qint64 invalid[] = {-1,
                              entry.last + 1,
                              entry.first + entry.wrap,
                              entry.first - entry.wrap,
                              entry.last + entry.wrap,
                              std::numeric_limits<qint64>::min(),
                              std::numeric_limits<qint64>::max()};
    for (qint64 value : invalid)
      QTest::newRow(qPrintable(QString("%1/%2").arg(entry.path).arg(value)))
          << field << value;
    if (QString::fromLatin1(entry.path) == "sampleTypes[0].sampleType") {
      QTest::newRow("sample-gap-start") << field << qint64(24);
      QTest::newRow("sample-gap-end") << field << qint64(99);
    }
    if (QString::fromLatin1(entry.path) == "curves[0].method") {
      QTest::newRow("method-below-int")
          << field << qint64(std::numeric_limits<int>::min()) - 1;
      QTest::newRow("method-above-int")
          << field << qint64(std::numeric_limits<int>::max()) + 1;
    }
  }
}
ItemPo completeFixture() {
  auto d = fixture();
  d.bindings = {{-2, -3, -4, -5}};
  d.peaks = {{PeakType::PT_C, 0, 100, 10}};
  return d;
}
ItemPo moduleFixture() {
  auto d = completeFixture();
  d.name = QStringLiteral("Project");
  d.code = QStringLiteral("CODE");
  d.batchNumber = QStringLiteral("20261112");
  d.subItems[0].name = QStringLiteral("Test");
  return d;
}
bool hasPath(const ItemValidationResult &result, const QString &path) {
  for (const auto &error : result.errors)
    if (error.path == path)
      return true;
  return false;
}
} // namespace
class ItemValidationTest : public QObject {
  Q_OBJECT
private slots:
  void subItemNamesAreRequiredOnlyForExport_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("accepted");
    QTest::newRow("empty") << QString("") << false;
    QTest::newRow("whitespace") << QString(" \t\r\n ") << false;
    QTest::newRow("named") << QString("Test") << true;
  }
  void subItemNamesAreRequiredOnlyForExport() {
    QFETCH(QString, name);
    QFETCH(bool, accepted);
    auto d = completeFixture();
    d.subItems[0].name = name;
    QVERIFY(validateItem(d, ValidationMode::Draft).isValid());
    const auto result = validateItem(d, ValidationMode::Export);
    QCOMPARE(result.isValid(), accepted);
    if (!accepted)
      QVERIFY(hasPath(result, "subItems[0].name"));
  }
  void subItemNamePackaging_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("card");
    QTest::addColumn<bool>("accepted");
    for (bool card : {false, true}) {
      const QString format = card ? "card" : "qr";
      QTest::newRow(qPrintable(format + "/empty"))
          << QString("") << card << false;
      QTest::newRow(qPrintable(format + "/whitespace"))
          << QString(" \t\r\n ") << card << false;
      QTest::newRow(qPrintable(format + "/named"))
          << QString("Test") << card << true;
    }
  }
  void subItemNamePackaging() {
    QFETCH(QString, name);
    QFETCH(bool, card);
    QFETCH(bool, accepted);
    auto d = completeFixture();
    d.subItems[0].name = name;
    QByteArray bytes = "unchanged";
    QString error;
    QCOMPARE(card ? ItemPackageCodec::encodeCard(d, 4000, bytes, &error)
                  : ItemPackageCodec::encodeQr(d, bytes, &error),
             accepted);
    if (!accepted) {
      QCOMPARE(error, QStringLiteral("检测项目名称不能为空。"));
      QCOMPARE(bytes, QByteArray("unchanged"));
    } else {
      ItemPo decoded;
      QVERIFY2(card ? ItemPackageCodec::decodeCard(bytes, decoded, &error)
                    : ItemPackageCodec::decodeQr(bytes, decoded, &error),
               qPrintable(error));
      QCOMPARE(decoded.subItems[0].name, name);
    }
  }
  void invalidEnumValuesAreRejectedBeforeNarrowing_data() { invalidEnumData(); }
  void invalidEnumValuesAreRejectedBeforeNarrowing() {
    QFETCH(int, field);
    QFETCH(qint64, value);
    auto d = completeFixture();
    enumFields[field].value(d) = value;
    for (auto mode : {ValidationMode::Draft, ValidationMode::Export})
      QVERIFY2(hasPath(validateItem(d, mode), enumFields[field].path),
               enumFields[field].path);
  }
  void invalidEnumValuesCannotBeSaved_data() { invalidEnumData(); }
  void invalidEnumValuesCannotBeSaved() {
    QFETCH(int, field);
    QFETCH(qint64, value);
    qx::QxSqlDatabase::clearAllDatabases();
    QTemporaryDir dir;
    QString error;
    QVERIFY2(
        DatabaseInitializer::createTables(dir.filePath("enums.db"), &error),
        qPrintable(error));
    ItemRepository repo;
    auto d = completeFixture();
    enumFields[field].value(d) = value;
    SaveResult saved;
    saved.document.id = 999;
    QVERIFY(!repo.save({}, d, saved, &error));
    QVERIFY2(error.contains(enumFields[field].path), qPrintable(error));
    QCOMPARE(saved.document.id, EntityId(999));
    QCOMPARE(repo.count(), qint64(0));
  }
  void invalidEnumValuesCannotBePackaged_data() { invalidEnumData(); }
  void invalidEnumValuesCannotBePackaged() {
    QFETCH(int, field);
    QFETCH(qint64, value);
    auto d = completeFixture();
    enumFields[field].value(d) = value;
    QString error;
    fluor::ItemPackage proto;
    proto.mutable_item()->set_name("unchanged");
    const auto original = proto.SerializeAsString();
    QVERIFY(!ItemProtoMapper::toProto(d, proto, &error));
    QCOMPARE(proto.SerializeAsString(), original);
    QByteArray bytes = "unchanged";
    QVERIFY(!ItemPackageCodec::encodeQr(d, bytes, &error));
    QCOMPARE(bytes, QByteArray("unchanged"));
    QVERIFY(!ItemPackageCodec::encodeCard(d, 4000, bytes, &error));
    QCOMPARE(bytes, QByteArray("unchanged"));
  }
  void validEnumBoundariesCanBeSaved_data() {
    QTest::addColumn<bool>("upper");
    QTest::newRow("lower-enum-boundaries") << false;
    QTest::newRow("upper-enum-boundaries") << true;
  }
  void validEnumBoundariesCanBeSaved() {
    QFETCH(bool, upper);
    qx::QxSqlDatabase::clearAllDatabases();
    QTemporaryDir dir;
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(dir.filePath("valid-enums.db"),
                                               &error),
             qPrintable(error));
    auto d = completeFixture();
    for (const auto &field : enumFields)
      field.value(d) = upper ? field.last : field.first;
    if (upper) {
      calibfit::Coefficients coefficients{};
      coefficients.degree = 2;
      coefficients.segment_count = 1;
      coefficients.coeff_count = 3;
      coefficients.segments[0].coeffs[1] = 1;
      d.curves[0].coefficients = coefficients;
    }
    QVERIFY2(validateItem(d).isValid(), qPrintable(validateItem(d).message()));
    QVERIFY2(validateItem(d, ValidationMode::Export).isValid(),
             qPrintable(validateItem(d, ValidationMode::Export).message()));
    ItemRepository repo;
    SaveResult saved;
    QVERIFY2(repo.save({}, d, saved, &error), qPrintable(error));
    ItemPo loaded;
    QVERIFY2(repo.load(saved.document.id, loaded, &error), qPrintable(error));
    for (const auto &field : enumFields)
      QCOMPARE(field.value(loaded), field.value(d));
  }
  void exportRejectsCollapsedFloatIntervals() {
    auto d = fixture();
    d.bindings = {{-2, -3, -4, -5}};
    d.rangeProfiles[0].ranges = {{1, 1.00000001, {}, true}};
    QVERIFY(validateItem(d));
    QVERIFY(!validateItem(d, ValidationMode::Export));
    d.rangeProfiles[0].ranges = {{0, 100, {}, true}};
    d.curves[0].lineMin = 1;
    d.curves[0].lineMax = 1.00000001;
    QVERIFY(validateItem(d));
    QVERIFY(!validateItem(d, ValidationMode::Export));
    d.curves[0].lineMax = 1;
    QVERIFY(validateItem(d, ValidationMode::Export));
  }
  void exportRejectsCalibrationFactorThatCrossesInverseBranch() {
    auto d = completeFixture();
    auto &curve = d.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::Poly);
    curve.lineMin = 2;
    curve.lineMax = 3;
    calibfit::Coefficients c{};
    c.degree = 2;
    c.segment_count = 1;
    c.coeff_count = 3;
    c.segments[0].coeffs[0] = 1;
    c.segments[0].coeffs[1] = -2;
    c.segments[0].coeffs[2] = 1; // (x-1)^2
    curve.coefficients = c;
    auto &binding = d.bindings[0];
    binding.calibrationFactor = 0.5;
    QVERIFY(validateItem(d, ValidationMode::Export).isValid());
    binding.calibrationFactor = 6;
    QVERIFY(validateItem(d, ValidationMode::Draft).isValid());
    QVERIFY(hasPath(validateItem(d, ValidationMode::Export),
                    "bindings[0].calibrationFactor"));
    QByteArray bytes = "unchanged";
    QString error;
    QVERIFY(!ItemPackageCodec::encodeQr(d, bytes, &error));
    QCOMPARE(bytes, QByteArray("unchanged"));
    QVERIFY(!ItemPackageCodec::encodeCard(d, 4000, bytes, &error));
    QCOMPARE(bytes, QByteArray("unchanged"));
    binding.calibrationFactor = 1;
    QVERIFY(validateItem(d, ValidationMode::Export).isValid());
  }
  void fittedPolynomialUsesDeclaredDomain_data() {
    QTest::addColumn<double>("low");
    QTest::addColumn<double>("high");
    QTest::addColumn<bool>("decreasing");
    QTest::addColumn<bool>("accepted");
    QTest::newRow("increasing-reverses-before-first-point")
        << 0.0 << 100.0 << false << false;
    QTest::newRow("decreasing-reverses-before-first-point")
        << 0.0 << 100.0 << true << false;
    QTest::newRow("increasing-within-calibration-points")
        << 2.0 << 4.0 << false << true;
    QTest::newRow("decreasing-within-calibration-points")
        << 2.0 << 4.0 << true << true;
  }
  void fittedPolynomialUsesDeclaredDomain() {
    QFETCH(double, low);
    QFETCH(double, high);
    QFETCH(bool, decreasing);
    QFETCH(bool, accepted);
    calibfit::PcModelAdapter model;
    model.setDomain(low, high);
    const std::vector<double> responses = decreasing
                                              ? std::vector<double>{-1, -4, -9}
                                              : std::vector<double>{1, 4, 9};
    QVERIFY(
        model.fit(calibfit::FittingAlgo::Poly, {2, 3, 4}, responses, {}, 2));
    auto d = completeFixture();
    auto &curve = d.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::Poly);
    curve.lineMin = low;
    curve.lineMax = high;
    curve.coefficients = model.coefficients();
    // Keep existing fitted drafts editable so their declared domain can be fixed.
    QVERIFY(validateItem(d, ValidationMode::Draft).isValid());
    QVERIFY(validateModuleInputs(d, ValidationModule::Calibration));
    const auto result = validateItem(d, ValidationMode::Export);
    QCOMPARE(result.isValid(), accepted);
    if (!accepted)
      QVERIFY(hasPath(result, "curves[0].lineMin"));
    QString error;
    QByteArray qr = "unchanged", card = "unchanged";
    QCOMPARE(ItemPackageCodec::encodeQr(d, qr, &error), accepted);
    QCOMPARE(ItemPackageCodec::encodeCard(d, 4000, card, &error), accepted);
    if (accepted) {
      ItemPo decoded;
      QVERIFY2(ItemPackageCodec::decodeQr(qr, decoded, &error),
               qPrintable(error));
      QVERIFY2(ItemPackageCodec::decodeCard(card, decoded, &error),
               qPrintable(error));
    } else {
      QCOMPARE(qr, QByteArray("unchanged"));
      QCOMPARE(card, QByteArray("unchanged"));
    }
  }
  void scalarExportValidatesTheTransmittedDomain_data() {
    QTest::addColumn<double>("low");
    QTest::addColumn<bool>("accepted");
    QTest::newRow("turning-interval") << .01 << false;
    QTest::newRow("float-crosses-turning-point")
        << (std::exp(-3.0) + 1e-10) << false;
    QTest::newRow("monotone-branch") << .051 << true;
  }
  void scalarExportValidatesTheTransmittedDomain() {
    QFETCH(double, low);
    QFETCH(bool, accepted);
    auto d = completeFixture();
    auto &curve = d.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::Exp5P);
    curve.lineMin = low;
    curve.lineMax = .1;
    calibfit::Coefficients c{};
    // The log-polynomial exponent has a stationary point at x=exp(-3).
    // Its float32 lower bound rounds across that point in the middle case.
    const double values[] = {1, -3, -.5, 0, 1};
    calibfit::set_scalars(c, values, 5);
    curve.coefficients = c;
    QVERIFY(validateItem(d, ValidationMode::Draft).isValid());
    // Transmission rounding only determines export eligibility, not draft input.
    QVERIFY(validateModuleInputs(d, ValidationModule::Calibration));
    const auto result = validateItem(d, ValidationMode::Export);
    QCOMPARE(result.isValid(), accepted);
    if (!accepted)
      QVERIFY(hasPath(result, "curves[0].lineMin"));
    QByteArray qr = "unchanged";
    QString error;
    QCOMPARE(ItemPackageCodec::encodeQr(d, qr, &error), accepted);
    if (!accepted)
      QCOMPARE(qr, QByteArray("unchanged"));
  }
  void reversingCurveDraftCanBeReopenedForRepair() {
    qx::QxSqlDatabase::clearAllDatabases();
    QTemporaryDir dir;
    QString error;
    QVERIFY2(
        DatabaseInitializer::createTables(dir.filePath("repair.db"), &error),
        qPrintable(error));
    auto d = completeFixture();
    auto &curve = d.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::Poly);
    calibfit::Coefficients c{};
    c.degree = 2;
    c.segment_count = 1;
    c.coeff_count = 3;
    c.segments[0].x0 = 2;
    c.segments[0].coeffs[0] = 1;
    c.segments[0].coeffs[1] = 2;
    c.segments[0].coeffs[2] = 1; // y = (x - 1)^2
    curve.coefficients = c;
    ItemRepository repo;
    SaveResult saved;
    QVERIFY2(repo.save({}, d, saved, &error), qPrintable(error));
    ItemPo reopened;
    QVERIFY2(repo.load(saved.document.id, reopened, &error), qPrintable(error));
    QVERIFY(!validateItem(reopened, ValidationMode::Export).isValid());
    reopened.curves[0].lineMin = 2;
    reopened.curves[0].lineMax = 4;
    QVERIFY(validateItem(reopened, ValidationMode::Export).isValid());
  }
  void continuousSegmentsCanExport_data() {
    QTest::addColumn<int>("method");
    QTest::addColumn<int>("direction");
    for (auto method :
         {calibfit::FittingAlgo::MultiLine, calibfit::FittingAlgo::SplineCubic,
          calibfit::FittingAlgo::Poly})
      for (int direction : {-1, 1})
        QTest::newRow(
            qPrintable(QString("%1/%2").arg(int(method)).arg(direction)))
            << int(method) << direction;
  }
  void continuousSegmentsCanExport() {
    QFETCH(int, method);
    QFETCH(int, direction);
    auto d = completeFixture();
    auto &curve = d.curves[0];
    curve.method = method;
    calibfit::Coefficients c{};
    c.degree = method == int(calibfit::FittingAlgo::Poly) ? 2 : 0;
    c.coeff_count = method == int(calibfit::FittingAlgo::MultiLine)     ? 2
                    : method == int(calibfit::FittingAlgo::SplineCubic) ? 4
                                                                        : 3;
    c.segment_count = 2;
    for (int i = 0; i < 2; ++i) {
      auto &segment = c.segments[i];
      segment.x0 = float(i + 2);
      if (method == int(calibfit::FittingAlgo::MultiLine))
        segment.coeffs[0] = float(direction);
      else {
        segment.coeffs[0] = float(direction * (i + 2));
        segment.coeffs[1] = float(direction);
      }
    }
    curve.coefficients = c;
    const auto result = validateItem(d, ValidationMode::Export);
    QVERIFY2(result.isValid(), qPrintable(result.message()));
    QString error;
    QByteArray qr, card;
    QVERIFY2(ItemPackageCodec::encodeQr(d, qr, &error), qPrintable(error));
    QVERIFY2(ItemPackageCodec::encodeCard(d, 4000, card, &error),
             qPrintable(error));
  }
  void discontinuousSegmentsAreRejected_data() {
    QTest::addColumn<int>("method");
    QTest::newRow("multiline") << int(calibfit::FittingAlgo::MultiLine);
    QTest::newRow("spline") << int(calibfit::FittingAlgo::SplineCubic);
    QTest::newRow("polynomial") << int(calibfit::FittingAlgo::Poly);
  }
  void discontinuousSegmentsAreRejected() {
    QFETCH(int, method);
    auto d = completeFixture();
    auto &curve = d.curves[0];
    curve.method = method;
    calibfit::Coefficients c{};
    c.degree = method == int(calibfit::FittingAlgo::Poly) ? 2 : 0;
    c.coeff_count = method == int(calibfit::FittingAlgo::MultiLine)     ? 2
                    : method == int(calibfit::FittingAlgo::SplineCubic) ? 4
                                                                        : 3;
    c.segment_count = 2;
    c.segments[1].x0 = 50;
    if (method == int(calibfit::FittingAlgo::MultiLine)) {
      c.segments[0].coeffs[0] = c.segments[1].coeffs[0] = 1;
      c.segments[1].coeffs[1] = 1;
    } else {
      c.segments[0].coeffs[1] = c.segments[1].coeffs[1] = 1;
      c.segments[1].coeffs[0] = 51;
    }
    curve.coefficients = c;
    QVERIFY(validateItem(d, ValidationMode::Draft).isValid());
    QVERIFY(
        hasPath(validateItem(d, ValidationMode::Export), "curves[0].lineMin"));
  }
  void segmentJoinsAtDomainBoundary_data() {
    QTest::addColumn<int>("method");
    QTest::addColumn<double>("low");
    QTest::addColumn<double>("high");
    QTest::addColumn<bool>("continuous");
    QTest::addColumn<bool>("accepted");
    for (auto method :
         {calibfit::FittingAlgo::MultiLine, calibfit::FittingAlgo::SplineCubic,
          calibfit::FittingAlgo::Poly}) {
      for (bool continuous : {false, true}) {
        const QString prefix = QString("%1/%2/")
                                   .arg(int(method))
                                   .arg(continuous ? "continuous" : "jump");
        QTest::newRow(qPrintable(prefix + "upper-join"))
            << int(method) << 0.0 << 50.0 << continuous << continuous;
        QTest::newRow(qPrintable(prefix + "below-join"))
            << int(method) << 0.0 << 49.0 << continuous << true;
        QTest::newRow(qPrintable(prefix + "lower-join"))
            << int(method) << 50.0 << 100.0 << continuous << true;
        QTest::newRow(qPrintable(prefix + "above-join"))
            << int(method) << 51.0 << 100.0 << continuous << true;
      }
    }
  }
  void segmentJoinsAtDomainBoundary() {
    QFETCH(int, method);
    QFETCH(double, low);
    QFETCH(double, high);
    QFETCH(bool, continuous);
    QFETCH(bool, accepted);
    auto d = completeFixture();
    auto &curve = d.curves[0];
    curve.method = method;
    curve.lineMin = low;
    curve.lineMax = high;
    calibfit::Coefficients c{};
    c.degree = method == int(calibfit::FittingAlgo::Poly) ? 2 : 0;
    c.coeff_count = method == int(calibfit::FittingAlgo::MultiLine)     ? 2
                    : method == int(calibfit::FittingAlgo::SplineCubic) ? 4
                                                                        : 3;
    c.segment_count = 2;
    c.segments[1].x0 = 50;
    if (method == int(calibfit::FittingAlgo::MultiLine)) {
      c.segments[0].coeffs[0] = c.segments[1].coeffs[0] = 1;
      c.segments[1].coeffs[1] = continuous ? 0 : -100;
    } else {
      c.segments[0].coeffs[1] = c.segments[1].coeffs[1] = 1;
      c.segments[1].coeffs[0] = continuous ? 50 : -50;
    }
    curve.coefficients = c;
    calibfit::PcModelAdapter model;
    QVERIFY(model.create(calibfit::FittingAlgo(method), c));
    model.setDomain(low, high);
    // All three models select the following segment at the join itself.
    QCOMPARE(model.forward(49), 49.0);
    QCOMPARE(model.forward(50), continuous ? 50.0 : -50.0);
    QVERIFY(validateItem(d, ValidationMode::Draft).isValid());
    const auto result = validateItem(d, ValidationMode::Export);
    QCOMPARE(result.isValid(), accepted);
    QString error;
    QByteArray qr = "unchanged", card = "unchanged";
    QCOMPARE(ItemPackageCodec::encodeQr(d, qr, &error), accepted);
    QCOMPARE(ItemPackageCodec::encodeCard(d, 4000, card, &error), accepted);
    if (accepted) {
      const double middle = (low + high) / 2;
      QVERIFY(std::abs(model.inverse(model.forward(middle)) - middle) < 1e-6);
      ItemPo decoded;
      QVERIFY2(ItemPackageCodec::decodeQr(qr, decoded, &error),
               qPrintable(error));
      QVERIFY2(ItemPackageCodec::decodeCard(card, decoded, &error),
               qPrintable(error));
    } else {
      QVERIFY(hasPath(result, "curves[0].lineMin"));
      QCOMPARE(qr, QByteArray("unchanged"));
      QCOMPARE(card, QByteArray("unchanged"));
    }
  }
  void splineDerivativeReversalInsideDomainIsRejected() {
    auto d = completeFixture();
    auto &curve = d.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::SplineCubic);
    curve.lineMax = 1;
    calibfit::Coefficients c{};
    c.segment_count = 1;
    c.coeff_count = 4;
    // y' = (x - 0.5)^2 - 0.01: positive endpoints, negative interior.
    c.segments[0].coeffs[1] = 0.24f;
    c.segments[0].coeffs[2] = -0.5f;
    c.segments[0].coeffs[3] = 1.0f / 3.0f;
    curve.coefficients = c;
    QVERIFY(
        hasPath(validateItem(d, ValidationMode::Export), "curves[0].lineMin"));
  }
  void unusedCoefficientMetadataIsRejected() {
    auto d = fixture();
    d.curves[0].coefficients->degree = 255;
    QVERIFY(!validateItem(d));
    QVERIFY(hasPath(validateModuleInputs(d, ValidationModule::Calibration),
                    "curves[0].coefficients"));
    d = fixture();
    d.curves[0].coefficients->coeff_count = 2;
    QVERIFY(!validateItem(d));
    QVERIFY(hasPath(validateModuleInputs(d, ValidationModule::Calibration),
                    "curves[0].coefficients"));
  }
  void savedEntitiesStaySortedAndNewEntitiesStayAtEnd() {
    auto d = fixture();
    d.subItems = {{2}, {1}};
    QVERIFY(!validateItem(d));
    d.subItems = {{-20}, {1}};
    QVERIFY(!validateItem(d));
    d.subItems = {{1}, {2}, {-20}, {-10}};
    QVERIFY(validateItem(d));
  }
  void bindingReferencesHaveOwners() {
    auto d = fixture();
    d.bindings = {{-2, -3, -3, -5}}; // sample identity is not a curve identity
    QVERIFY(hasPath(validateItem(d), "bindings[0].curveId"));
  }
  void partialCalibrationPointsCanBeSavedButNotExported() {
    auto d = completeFixture();
    FittPointPo point;
    point.concentration = 0.0;
    d.curves[0].points.append(point);
    QVERIFY(validateItem(d, ValidationMode::Draft));
    QVERIFY(validateModuleInputs(d, ValidationModule::Calibration));
    QVERIFY(hasPath(validateItem(d, ValidationMode::Export), "curves[0].points[0]"));
    auto unused = d.curves[0];
    unused.id = TemporaryIdAllocator(d).next();
    unused.name = "Unused";
    unused.coefficients.reset();
    d.curves.append(unused);
    d.curves[0].points.last().response = 0.0;
    QVERIFY(validateItem(d, ValidationMode::Export));
    d.curves[0].points.last().response = QStringLiteral("invalid");
    QVERIFY(!validateItem(d, ValidationMode::Draft));
  }
  void draftAllowsPartialBindings() {
    auto d = fixture();
    d.bindings = {{-2, -3, -4, 0}};
    QVERIFY(validateItem(d).isValid());
    QVERIFY(!validateItem(d, ValidationMode::Export).isValid());
  }
  void emptyBindingMeansAbsent() {
    auto d = fixture();
    d.bindings = {{-2, -3, {}, {}}};
    QVERIFY(validateItem(d).isValid());
    normalizeEmptyBindings(d);
    QVERIFY(d.bindings.isEmpty());
  }
  void exportRequiresCompleteMatrix() {
    auto d = fixture();
    d.subItems.clear();
    d.sampleTypes.clear();
    TemporaryIdAllocator ids(d);
    for (int i = 0; i < 5; ++i)
      d.subItems.append(SubItemPo{ids.next()});
    for (int i = 0; i < 6; ++i)
      d.sampleTypes.append({ids.next(), SampType(i)});
    for (const auto &sub : d.subItems)
      for (const auto &sample : d.sampleTypes)
        d.bindings.append({sub.id, sample.id, -4, -5});
    QCOMPARE(d.bindings.size(), 30);
    QVERIFY(validateItem(d, ValidationMode::Export).isValid());
    d.bindings.removeLast();
    QVERIFY(!validateItem(d, ValidationMode::Export).isValid());
  }
  void overlappingRangesAreAllowed() {
    auto d = fixture();
    d.rangeProfiles[0].ranges = {{0, 10, {}, true}, {10, 20, {}, false}};
    QVERIFY(validateItem(d).isValid());
    d.rangeProfiles[0].ranges[1].minValue = 9;
    QVERIFY(validateItem(d).isValid());
    d.rangeProfiles[0].ranges = {{0, 10, {}, false}};
    QVERIFY(!validateItem(d).isValid());
    d.rangeProfiles[0].ranges.clear();
    QVERIFY(!validateItem(d).isValid());
  }
  void negativePeakStartIsRejected() {
    auto d = fixture();
    d.peaks = {{PeakType::PT_C, -1, 100, 10}};
    QVERIFY(hasPath(validateItem(d), "peaks[0].startPos"));
  }
  void sampleEnumIsNotCapacity() {
    auto d = fixture();
    d.sampleTypes = {{-10, SampType::WholeBlood},
                     {-11, SampType::Serum},
                     {-12, SampType::Plasma},
                     {-13, SampType::Tears},
                     {-14, SampType::ConjunctivalSecretions},
                     {-15, SampType::Other}};
    QVERIFY(validateItem(d).isValid());
    d.sampleTypes[5].sampleType = qint64(SampType(99));
    QVERIFY(!validateItem(d).isValid());
  }
  void invalidIdentityAndDuplicateBindingAreRejected() {
    auto d = fixture();
    d.curves[0].id = -3;
    QVERIFY(!validateItem(d).isValid());
    d = fixture();
    d.bindings = {{-2, -3, -4, -5}, {-2, -3, -4, -5}};
    QVERIFY(!validateItem(d).isValid());
    d = fixture();
    d.subItems[0].id = 0;
    QVERIFY(!validateItem(d).isValid());
  }
  void savedIdentityIsScopedToEntityType() {
    auto d = fixture();
    d.id = 1;
    d.subItems[0].id = 1;
    d.sampleTypes[0].id = 1;
    d.curves[0].id = 1;
    d.rangeProfiles[0].id = 1;
    d.bindings = {{1, 1, 1, 1}};
    QVERIFY(validateItem(d, ValidationMode::Export).isValid());
  }
  void textCharacterBoundaries_data() {
    QTest::addColumn<QString>("field");
    QTest::addColumn<int>("module");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("message");
    const int project = int(ValidationModule::Project);
    const auto names = [project](const char *tag, const QString &text) {
      QTest::newRow(qPrintable(QString("project-%1").arg(tag)))
          << QString("name") << project << text
          << QStringLiteral("项目名称超出1个字符。");
      QTest::newRow(qPrintable(QString("sub-item-%1").arg(tag)))
          << QString("subItems[0].name") << project << text
          << QStringLiteral("检测项目名称超出1个字符。");
    };
    names("chinese", QStringLiteral("中").repeated(30));
    names("mixed-slash", QStringLiteral("中A/").repeated(10));
    names("supplementary", QStringLiteral("𠀀").repeated(30));
    QTest::newRow("code") << QString("code") << project
                          << QString(10, QLatin1Char('A'))
                          << QStringLiteral("项目代号超出1个字符。");
    QTest::newRow("batch") << QString("batchNumber") << project
                           << QString(20, QLatin1Char('1'))
                           << QStringLiteral("试剂批号超出1个字符。");
    QTest::newRow("unit-chinese") << QString("subItems[0].unit") << project
                                  << QStringLiteral("中").repeated(10)
                                  << QStringLiteral("单位超出1个字符。");
    QTest::newRow("label-ascii")
        << QString("rangeProfiles[0].ranges[0].label")
        << int(ValidationModule::Calibration) << QString(120, QLatin1Char('L'))
        << QStringLiteral("参考范围标签超出1个字符。");
    QTest::newRow("label-chinese")
        << QString("rangeProfiles[0].ranges[0].label")
        << int(ValidationModule::Calibration)
        << QStringLiteral("中").repeated(120)
        << QStringLiteral("参考范围标签超出1个字符。");
    QTest::newRow("label-supplementary")
        << QString("rangeProfiles[0].ranges[0].label")
        << int(ValidationModule::Calibration)
        << QStringLiteral("𠀀").repeated(120)
        << QStringLiteral("参考范围标签超出1个字符。");
  }
  void textCharacterBoundaries() {
    QFETCH(QString, field);
    QFETCH(int, module);
    QFETCH(QString, text);
    QFETCH(QString, message);
    auto d = moduleFixture();
    QString *value = field == "name"               ? &d.name
                     : field == "code"             ? &d.code
                     : field == "batchNumber"      ? &d.batchNumber
                     : field == "subItems[0].name" ? &d.subItems[0].name
                     : field == "subItems[0].unit"
                         ? &d.subItems[0].unit
                         : &d.rangeProfiles[0].ranges[0].label;
    *value = text;
    const auto owner = ValidationModule(module);
    QVERIFY(validateModuleInputs(d, owner));
    QVERIFY(validateItem(d, ValidationMode::Export));
    value->append('A');
    QVERIFY(validateItem(d, ValidationMode::Draft));
    for (const auto &result : {validateModuleInputs(d, owner),
                               validateItem(d, ValidationMode::Export)}) {
      QVERIFY(hasPath(result, field));
      QCOMPARE(result.userMessage(), message);
    }
    QCOMPARE(*value, text + QLatin1Char('A'));
  }
  void userMessageShowsOnlyFirstError() {
    auto d = moduleFixture();
    d.name = QStringLiteral("中").repeated(31);
    d.subItems[0].unit = QStringLiteral("中").repeated(11);
    const auto result = validateModuleInputs(d, ValidationModule::Project);
    QCOMPARE(result.errors.size(), 2);
    QCOMPARE(result.errors.first().path, QString("name"));
    QVERIFY(hasPath(result, "subItems[0].unit"));
    QCOMPARE(result.userMessage(), QStringLiteral("项目名称超出1个字符。"));
    QCOMPARE(result.userMessage(), result.errors.first().message);
  }
  void moduleValidationDoesNotInspectOtherModules() {
    auto d = moduleFixture();
    d.name = QStringLiteral("中").repeated(31);
    d.curves[0].method = -1;
    d.measurements = {{-6, -3, -1, {}}};
    d.serialNumber = -1;
    const auto project = validateModuleInputs(d, ValidationModule::Project);
    QCOMPARE(project.errors.size(), 2);
    QCOMPARE(project.errors.first().path, QString("name"));
    QVERIFY(hasPath(project, "serialNumber")); // Editable in Project and Card.
    const auto calibration =
        validateModuleInputs(d, ValidationModule::Calibration);
    QVERIFY(hasPath(calibration, "curves[0].method"));
    QVERIFY(!hasPath(calibration, "name"));
    QVERIFY(!hasPath(calibration, "serialNumber"));
    QVERIFY(!hasPath(calibration, "measurements[0].solutionIndex"));
    const auto measurement =
        validateModuleInputs(d, ValidationModule::Measurement);
    QCOMPARE(measurement.errors.size(), 1);
    QCOMPARE(measurement.errors.first().path,
             QString("measurements[0].solutionIndex"));
    const auto card = validateModuleInputs(d, ValidationModule::Card);
    QCOMPARE(card.errors.size(), 1);
    QCOMPARE(card.errors.first().path, QString("serialNumber"));
  }
  void metadataDialogValidatesOnlyEditableMetadata() {
    auto d = moduleFixture();
    d.subItems[0].name = QStringLiteral("中").repeated(31);
    d.curves[0].method = -1;
    d.rangeProfiles[0].ranges.clear();
    d.measurements = {{-6, -3, -1, {}}};
    QVERIFY(validateProjectMetadata(d));
    d.name.clear();
    const auto result = validateProjectMetadata(d);
    QCOMPARE(result.errors.size(), 1);
    QCOMPARE(result.errors.first().path, QString("name"));
    QVERIFY(result.userMessage().contains(QString::fromUtf8("项目名称")));
  }
  void calibrationAndConfigurationKeepIncompleteDraftsEditable() {
    auto d = moduleFixture();
    d.curves[0].coefficients.reset();
    d.bindings = {{-2, -3, -4, 0}};
    QVERIFY(validateItem(d, ValidationMode::Draft));
    QVERIFY(validateModuleInputs(d, ValidationModule::Calibration));
    QVERIFY(validateCalibrationConfiguration(d));
    QVERIFY(!validateItem(d, ValidationMode::Export));
    d.bindings.clear();
    QVERIFY(validateModuleInputs(d, ValidationModule::Calibration));
    QVERIFY(validateCalibrationConfiguration(d));
  }
  void configurationValidatesRangesAndReferencesOnly() {
    auto d = moduleFixture();
    d.name = QStringLiteral("中").repeated(31);
    d.curves[0].method = -1;
    d.curves[0].points = {{std::numeric_limits<double>::infinity(), 1}};
    QVERIFY(validateCalibrationConfiguration(d));
    d.rangeProfiles[0].ranges[0].label = QStringLiteral("中").repeated(121);
    auto result = validateCalibrationConfiguration(d);
    QCOMPARE(result.errors.size(), 1);
    QCOMPARE(result.errors.first().path,
             QString("rangeProfiles[0].ranges[0].label"));
    d.rangeProfiles[0].ranges[0].label.clear();
    d.bindings[0].curveId = -99;
    result = validateCalibrationConfiguration(d);
    QCOMPARE(result.errors.size(), 1);
    QCOMPARE(result.errors.first().path, QString("bindings[0].curveId"));
  }
  void calibrationExitChecksProtocolNumbersAndPointCapacity() {
    auto d = moduleFixture();
    d.curves[0].coefficients.reset();
    d.curves[0].lineMax = std::numeric_limits<double>::max();
    QVERIFY(validateItem(d, ValidationMode::Draft));
    QVERIFY(hasPath(validateModuleInputs(d, ValidationModule::Calibration),
                    "curves[0].lineMax"));
    QVERIFY(validateModuleInputs(d, ValidationModule::Project));
    d.curves[0].lineMax = 100;
    const auto maxPoints = int(calibfit::ItemLimits::max_points);
    d.curves[0].points = QVector<FittPointPo>(maxPoints, {1, 2});
    QVERIFY(validateModuleInputs(d, ValidationModule::Calibration));
    d.curves[0].points.append(FittPointPo{1, 2});
    QVERIFY(hasPath(validateModuleInputs(d, ValidationModule::Calibration),
                    "curves[0].points"));
    d.curves[0].points.clear();
    d.rangeProfiles[0].ranges = {{1, 1.00000001, {}, true}};
    QVERIFY(validateItem(d, ValidationMode::Draft));
    QVERIFY(hasPath(validateCalibrationConfiguration(d),
                    "rangeProfiles[0].ranges[0]"));
    QVERIFY(validateModuleInputs(d, ValidationModule::Project));
  }
  void floatOverflowIsRejectedForExport() {
    auto d = fixture();
    d.bindings = {{-2, -3, -4, -5}};
    d.rangeProfiles[0].ranges[0].maxValue = std::numeric_limits<double>::max();
    QVERIFY(validateItem(d).isValid());
    QVERIFY(!validateItem(d, ValidationMode::Export).isValid());
  }
  void pcOnlyLibraryNamesDoNotConsumeWireTextCapacity() {
    auto d = fixture();
    d.bindings = {{-2, -3, -4, -5}};
    d.curves[0].name = QString::fromUtf8("很长的本地曲线名称");
    d.rangeProfiles[0].name = QString::fromUtf8("参考范围组1");
    QVERIFY(validateItem(d, ValidationMode::Export).isValid());
  }
  void libraryNamesAreNonemptyAndUnique() {
    auto d = fixture();
    d.curves[0].name = " ";
    QVERIFY(hasPath(validateItem(d), "curves[0].name"));
    d = fixture();
    auto duplicate = d.curves[0];
    duplicate.id = -99;
    d.curves << duplicate;
    QVERIFY(hasPath(validateItem(d), "curves[1].name"));
    d = fixture();
    d.rangeProfiles[0].name = " ";
    QVERIFY(hasPath(validateItem(d), "rangeProfiles[0].name"));
    d = fixture();
    auto profile = d.rangeProfiles[0];
    profile.id = -99;
    d.rangeProfiles << profile;
    QVERIFY(hasPath(validateItem(d), "rangeProfiles[1].name"));
  }
  void measurementSolutionCapacity() {
    auto d = fixture();
    d.measurements = {{-6, -3, 19, {}}};
    QVERIFY(!hasPath(validateItem(d), "measurements[0].solutionIndex"));
    d.measurements[0].solutionIndex = 20;
    QVERIFY(hasPath(validateItem(d), "measurements[0].solutionIndex"));
    d.measurements[0].solutionIndex = -1;
    QVERIFY(hasPath(validateItem(d), "measurements[0].solutionIndex"));
  }
  void exportCollectionCapacities() {
    auto d = fixture();
    d.bindings = {{-2, -3, -4, -5}};
    TemporaryIdAllocator ids(d);
    while (d.curves.size() < 30) {
      auto curve = d.curves[0];
      curve.id = ids.next();
      curve.name = QString::number(curve.id);
      d.curves.append(curve);
    }
    while (d.rangeProfiles.size() < 30) {
      auto profile = d.rangeProfiles[0];
      profile.id = ids.next();
      profile.name = QString::number(profile.id);
      d.rangeProfiles.append(profile);
    }
    while (d.subItems.size() < 5)
      d.subItems.append(SubItemPo{ids.next()});
    while (d.sampleTypes.size() < 6)
      d.sampleTypes.append({ids.next(), SampType(d.sampleTypes.size())});
    d.peaks.clear();
    for (int i = 0; i < 6; ++i)
      d.peaks.append({PeakType(i), i * 100, i * 100 + 100, 20});
    d.curves[0].points = QVector<FittPointPo>(20, {1, 2});
    d.rangeProfiles[0].ranges.clear();
    for (int i = 0; i < 6; ++i)
      d.rangeProfiles[0].ranges.append({double(i), double(i + 1), {}, i == 0});
    d.bindings.clear();
    for (const auto &sub : d.subItems)
      for (const auto &sample : d.sampleTypes)
        d.bindings.append({sub.id, sample.id, -4, -5});
    QVERIFY(validateItem(d, ValidationMode::Export).isValid());
    auto over = d;
    over.curves.append(FittingPo{ids.next()});
    QVERIFY(hasPath(validateItem(over, ValidationMode::Export), "curves"));
    over = d;
    auto profile = d.rangeProfiles[0];
    profile.id = ids.next();
    over.rangeProfiles.append(profile);
    QVERIFY(
        hasPath(validateItem(over, ValidationMode::Export), "rangeProfiles"));
    over = d;
    over.subItems.append(SubItemPo{ids.next()});
    QVERIFY(hasPath(validateItem(over, ValidationMode::Export), "subItems"));
    over = d;
    over.sampleTypes.append({ids.next(), SampType::Other});
    QVERIFY(hasPath(validateItem(over, ValidationMode::Export), "sampleTypes"));
    over = d;
    over.peaks.append({PeakType::PT_C, 600, 700, 20});
    QVERIFY(hasPath(validateItem(over, ValidationMode::Export), "peaks"));
    over = d;
    over.bindings.append(d.bindings[0]);
    QVERIFY(hasPath(validateItem(over, ValidationMode::Export), "bindings"));
    over = d;
    over.curves[0].points.append({2, 3});
    QVERIFY(hasPath(validateItem(over, ValidationMode::Export),
                    "curves[0].points"));
    over = d;
    over.rangeProfiles[0].ranges.append({6, 7, {}, false});
    QVERIFY(hasPath(validateItem(over), "rangeProfiles[0].ranges"));
  }
  void polynomialSegmentsUsePolynomialCapacity() {
    auto d = fixture();
    auto &curve = d.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::Poly);
    calibfit::Coefficients c{};
    c.degree = 2;
    c.segment_count = 12;
    c.coeff_count = 3;
    for (int i = 0; i < 12; ++i) {
      c.segments[i].x0 = float(i);
      c.segments[i].coeffs[0] = float(i); // y = x across every join
      c.segments[i].coeffs[1] = 1;
    }
    curve.coefficients = c;
    for (int i = 1; i <= 11; ++i)
      curve.breakpoints.append(double(i));
    d.bindings = {{-2, -3, -4, -5}};
    QVERIFY(validateItem(d, ValidationMode::Export).isValid());
    curve.breakpoints.append(12);
    QVERIFY(hasPath(validateItem(d, ValidationMode::Export),
                    "curves[0].breakpoints"));
  }
  void collectingPointBoundaries() {
    auto d = fixture();
    d.collectingPoints = 600;
    QVERIFY(validateItem(d).isValid());
    d.collectingPoints = 1000;
    QVERIFY(validateItem(d).isValid());
    d.collectingPoints = 599;
    QVERIFY(!validateItem(d).isValid());
    d.collectingPoints = 1001;
    QVERIFY(!validateItem(d).isValid());
  }
  void measurementSampleReferenceAndImmutablePayload() {
    auto d = fixture();
    d.measurements = {{1, -3, 0, {}}};
    QVERIFY(validateItem(d).isValid());
    d.measurements[0].newPayload = "replaced";
    QVERIFY(hasPath(validateItem(d), "measurements[0].newPayload"));
    d.measurements[0] = {-6, -3, 0, "new"};
    QVERIFY(validateItem(d).isValid());
    d.measurements[0].sampleTypeId = -4;
    QVERIFY(hasPath(validateItem(d), "measurements[0].sampleTypeId"));
  }
  void nonfiniteAndUnsignedOverflowAreRejected() {
    auto d = fixture();
    d.curves[0].points = {{1, std::numeric_limits<double>::infinity()}};
    QVERIFY(!validateItem(d).isValid());
    d = fixture();
    d.incubationTime = -1;
    QVERIFY(!validateItem(d).isValid());
    d = fixture();
    d.topThreshold = qint64(1) << 32;
    QVERIFY(!validateItem(d).isValid());
  }
  void invalidFittedCoefficientsAreRejected() {
    auto d = fixture();
    d.curves[0].coefficients->scalars[0] =
        std::numeric_limits<float>::quiet_NaN();
    QVERIFY(!validateItem(d).isValid());
    d = fixture();
    d.curves[0].coefficients.reset();
    QVERIFY(validateItem(d).isValid());
    d.bindings = {{-2, -3, -4, -5}};
    QVERIFY(!validateItem(d, ValidationMode::Export).isValid());
  }
};
QTEST_GUILESS_MAIN(ItemValidationTest)
#include "ItemValidationTest.moc"
