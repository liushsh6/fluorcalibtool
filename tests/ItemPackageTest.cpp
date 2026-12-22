#include "database/calibfit/core/ItemLimits.hpp"
#include "database/codec/Backends.hpp"
#include "database/codec/ItemPackageCodec.h"
#include "database/codec/ItemProtoMapper.h"
#include "database/codec/PkgCodec.hpp"
#include "database/item/ItemValidation.h"
#include <QRandomGenerator>
#include <QtTest>
#include <limits>
class ItemPackageTest : public QObject {
  Q_OBJECT
  static ItemPo complete() {
    auto d = makeDefaultItemPo();
    TemporaryIdAllocator ids(d);
    d.name = "test";
    d.code = "T";
    d.batchNumber = "B";
    d.subItems.clear();
    d.sampleTypes.clear();
    d.curves.clear();
    d.rangeProfiles.clear();
    d.bindings.clear();
    for (int i = 0; i < 5; ++i) {
      SubItemPo s;
      s.id = ids.next();
      s.name = QString("S%1").arg(i);
      d.subItems.append(s);
    }
    for (int i = 0; i < 6; ++i)
      d.sampleTypes.append({ids.next(), static_cast<SampType>(i)});
    FittingPo c;
    c.id = ids.next();
    c.name = "curve";
    c.coefficients = calibfit::Coefficients{};
    c.coefficients->scalar_count = 2;
    c.coefficients->scalars[0] = 1;
    c.coefficients->scalars[1] = 0;
    d.curves.append(c);
    RangeProfilePo r;
    r.id = ids.next();
    r.name = "range";
    r.ranges.append({0, 100, "normal", true});
    d.rangeProfiles.append(r);
    for (const auto &s : d.subItems)
      for (const auto &t : d.sampleTypes)
        d.bindings.append({s.id, t.id, c.id, r.id});
    return d;
  }
private slots:
  void exportErrorsOnlyShowTheFieldAndOverflow() {
    auto document = complete();
    document.name = QString(31, QChar(0x540d));
    QByteArray bytes = "unchanged";
    QString error;
    QVERIFY(!ItemPackageCodec::encodeQr(document, bytes, &error));
    QCOMPARE(error, QString::fromUtf8("项目名称超出1个字符。"));
    QCOMPARE(bytes, QByteArray("unchanged"));
    document = complete();
    document.rangeProfiles[0].ranges[0].label = QString(121, QChar(0x6807));
    QVERIFY(!ItemPackageCodec::encodeCard(document, 4000, bytes, &error));
    QCOMPARE(error, QString::fromUtf8("参考范围结论超出1个字符。"));
    QCOMPARE(bytes, QByteArray("unchanged"));
  }
  void thirtyCharacterNamesRoundTrip_data() {
    QTest::addColumn<QString>("name");
    QTest::newRow("thirty-ascii") << QString(30, 'A');
    QTest::newRow("thirty-chinese") << QString(30, QChar(0x540d));
    QTest::newRow("thirty-mixed") << QString::fromUtf8("名称A").repeated(10);
    QTest::newRow("thirty-with-slashes")
        << QStringLiteral("CRP/hs-CRP").repeated(3);
    const uint supplementaryCjk = 0x20000;
    QTest::newRow("thirty-four-byte-cjk")
        << QString::fromUcs4(&supplementaryCjk, 1).repeated(30);
  }
  void thirtyCharacterNamesRoundTrip() {
    QFETCH(QString, name);
    QCOMPARE(name.toUcs4().size(), 30);
    auto document = complete();
    document.name = document.subItems[0].name = name;
    for (bool card : {false, true}) {
      QByteArray bytes;
      QString error;
      QVERIFY2(card
                   ? ItemPackageCodec::encodeCard(document, 4000, bytes, &error)
                   : ItemPackageCodec::encodeQr(document, bytes, &error),
               qPrintable(error));
      ItemPo decoded;
      QVERIFY2(card ? ItemPackageCodec::decodeCard(bytes, decoded, &error)
                    : ItemPackageCodec::decodeQr(bytes, decoded, &error),
               qPrintable(error));
      QCOMPARE(decoded.name, name);
      QCOMPARE(decoded.subItems[0].name, name);
    }
  }
  void thirtyOneCharacterNamesRejectBothFormats_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("subItem");
    const uint supplementaryCjk = 0x20000;
    const auto wide = QString::fromUcs4(&supplementaryCjk, 1).repeated(31);
    for (bool subItem : {false, true}) {
      const QByteArray prefix = subItem ? "sub-item-" : "project-";
      QTest::newRow((prefix + "ascii").constData())
          << QString(31, 'A') << subItem;
      QTest::newRow((prefix + "chinese").constData())
          << QString(31, QChar(0x540d)) << subItem;
      QTest::newRow((prefix + "four-byte-cjk").constData()) << wide << subItem;
    }
  }
  void thirtyOneCharacterNamesRejectBothFormats() {
    QFETCH(QString, name);
    QFETCH(bool, subItem);
    auto document = complete();
    if (subItem)
      document.subItems[0].name = name;
    else
      document.name = name;
    for (bool card : {false, true}) {
      QByteArray bytes = "unchanged";
      QString error;
      QVERIFY(
          !(card ? ItemPackageCodec::encodeCard(document, 4000, bytes, &error)
                 : ItemPackageCodec::encodeQr(document, bytes, &error)));
      QCOMPARE(bytes, QByteArray("unchanged"));
      QVERIFY(error.contains(QString::fromUtf8("1个字符")));
    }
  }
  void unitsAndLabelsAtCharacterLimitsRoundTrip_data() {
    QTest::addColumn<QString>("value");
    QTest::newRow("ascii") << QString(10, 'U');
    QTest::newRow("chinese") << QString(10, QChar(0x6807));
    QTest::newRow("mixed") << QString::fromUtf8("标U").repeated(5);
    const uint supplementaryCjk = 0x20000;
    QTest::newRow("four-byte-cjk")
        << QString::fromUcs4(&supplementaryCjk, 1).repeated(10);
  }
  void unitsAndLabelsAtCharacterLimitsRoundTrip() {
    QFETCH(QString, value);
    QCOMPARE(value.toUcs4().size(), 10);
    const auto label = value.repeated(12);
    QCOMPARE(label.toUcs4().size(), 120);
    auto document = complete();
    document.subItems[0].unit = value;
    document.rangeProfiles[0].ranges[0].label = label;
    for (bool card : {false, true}) {
      QByteArray bytes;
      QString error;
      QVERIFY2(card
                   ? ItemPackageCodec::encodeCard(document, 4000, bytes, &error)
                   : ItemPackageCodec::encodeQr(document, bytes, &error),
               qPrintable(error));
      ItemPo decoded;
      QVERIFY2(card ? ItemPackageCodec::decodeCard(bytes, decoded, &error)
                    : ItemPackageCodec::decodeQr(bytes, decoded, &error),
               qPrintable(error));
      QCOMPARE(decoded.subItems[0].unit, value);
      QCOMPARE(decoded.rangeProfiles[0].ranges[0].label, label);
    }
  }
  void overlongUnitsAndLabelsRejectBothFormats_data() {
    QTest::addColumn<bool>("unit");
    QTest::addColumn<QString>("value");
    const uint supplementaryCjk = 0x20000;
    for (bool unit : {false, true}) {
      const QByteArray prefix = unit ? "unit-" : "range-label-";
      const int length = unit ? 11 : 121;
      QTest::newRow((prefix + "ascii").constData())
          << unit << QString(length, 'L');
      QTest::newRow((prefix + "chinese").constData())
          << unit << QString(length, QChar(0x6807));
      QTest::newRow((prefix + "four-byte-cjk").constData())
          << unit << QString::fromUcs4(&supplementaryCjk, 1).repeated(length);
    }
  }
  void overlongUnitsAndLabelsRejectBothFormats() {
    QFETCH(bool, unit);
    QFETCH(QString, value);
    auto document = complete();
    if (unit)
      document.subItems[0].unit = value;
    else
      document.rangeProfiles[0].ranges[0].label = value;
    for (bool card : {false, true}) {
      QByteArray bytes = "unchanged";
      QString error;
      QVERIFY(
          !(card ? ItemPackageCodec::encodeCard(document, 4000, bytes, &error)
                 : ItemPackageCodec::encodeQr(document, bytes, &error)));
      QCOMPARE(bytes, QByteArray("unchanged"));
      QVERIFY(error.contains(QString::fromUtf8("1个字符")));
    }
  }
  void overlappingMultilineReferenceRangesRoundTrip() {
    auto d = complete();
    const QString lh = QStringLiteral("男性: 1.4～8.6mIU/mL\n女性:\n"
                                      "卵泡期: 2.4～12.6mIU/mL\n"
                                      "排卵期: 14～95.6mIU/mL\n"
                                      "黄体期: 1.0～11.4mIU/mL\n"
                                      "绝经期: 7.7～58.5mIU/mL");
    const QString nt = QStringLiteral("<75岁: <300 pg/mL\n≥75岁: <450 pg/mL");
    for (const auto &label : {lh, nt}) {
      d.rangeProfiles[0].ranges = {{1.4, 8.6, label, true, QStringLiteral("成人")},
                                   {2.4, 12.6, QStringLiteral("参考"), true}};
      QByteArray encoded;
      QString error;
      QVERIFY2(ItemPackageCodec::encodeQr(d, encoded, &error), qPrintable(error));
      QVERIFY(encoded.size() <= int(calibfit::ItemLimits::max_qr_chars));
      ItemPo decoded;
      QVERIFY2(ItemPackageCodec::decodeQr(encoded, decoded, &error), qPrintable(error));
      QCOMPARE(decoded.rangeProfiles[0].ranges.size(), 2);
      QCOMPARE(decoded.rangeProfiles[0].ranges[0].label, label);
      QCOMPARE(decoded.rangeProfiles[0].ranges[0].tag, QStringLiteral("成人"));
      QVERIFY(decoded.rangeProfiles[0].ranges[1].minValue <
              decoded.rangeProfiles[0].ranges[0].maxValue);
    }
  }
  void invalidFormulaAliasesDoNotProducePackages_data() {
    QTest::addColumn<qint64>("formula");
    QTest::newRow("positive-byte-alias") << qint64(256);
    QTest::newRow("negative-byte-alias") << qint64(-256);
    QTest::newRow("positive-word-alias") << (qint64(1) << 32);
    QTest::newRow("negative-word-alias") << -(qint64(1) << 32);
  }
  void invalidFormulaAliasesDoNotProducePackages() {
    QFETCH(qint64, formula);
    auto d = complete();
    d.subItems[0].formulaType = formula;
    QByteArray bytes = "unchanged";
    QString error;
    QVERIFY(!ItemPackageCodec::encodeQr(d, bytes, &error));
    QCOMPARE(bytes, QByteArray("unchanged"));
    QVERIFY(!ItemPackageCodec::encodeCard(d, 4000, bytes, &error));
    QCOMPARE(bytes, QByteArray("unchanged"));
  }
  void validEnumBoundariesRoundTrip_data() {
    QTest::addColumn<bool>("upper");
    QTest::newRow("lower-enum-boundaries") << false;
    QTest::newRow("upper-enum-boundaries") << true;
  }
  void validEnumBoundariesRoundTrip() {
    QFETCH(bool, upper);
    auto d = complete();
    d.deviceType = qint64(upper ? DeviceType::DT_Animal : DeviceType::DT_Fluor);
    d.peakAlgor = qint64(upper ? PeakAlgor::PCM_HighestSumMinusBaseline
                              : PeakAlgor::PCM_FluorAverage);
    d.topPeakType = d.bottomPeakType =
        qint64(upper ? PeakType::PT_T5 : PeakType::PT_C);
    d.sampleTypes[0].sampleType =
        qint64(upper ? SampType::Other : SampType::WholeBlood);
    d.peaks = {{upper ? PeakType::PT_T5 : PeakType::PT_C, 0, 100, 10}};
    auto &sub = d.subItems[0];
    sub.p1 = sub.p2 = sub.p3 = d.topPeakType;
    sub.formulaType =
        qint64(upper ? FormulaType::P1OverP2OverP3 : FormulaType::P1OverP2);
    auto &curve = d.curves[0];
    if (upper) {
      curve.method = qint64(calibfit::FittingAlgo::Poly);
      curve.coefficients = calibfit::Coefficients{};
      curve.coefficients->degree = 2;
      curve.coefficients->segment_count = 1;
      curve.coefficients->coeff_count = 3;
      curve.coefficients->segments[0].coeffs[1] = 1;
    }
    for (bool card : {false, true}) {
      QByteArray bytes;
      QString error;
      QVERIFY2(card ? ItemPackageCodec::encodeCard(d, 4000, bytes, &error)
                    : ItemPackageCodec::encodeQr(d, bytes, &error),
               qPrintable(error));
      ItemPo out;
      QVERIFY2(card ? ItemPackageCodec::decodeCard(bytes, out, &error)
                    : ItemPackageCodec::decodeQr(bytes, out, &error),
               qPrintable(error));
      QCOMPARE(out.deviceType, d.deviceType);
      QCOMPARE(out.peakAlgor, d.peakAlgor);
      QCOMPARE(out.topPeakType, d.topPeakType);
      QCOMPARE(out.bottomPeakType, d.bottomPeakType);
      QCOMPARE(out.subItems[0].p1, sub.p1);
      QCOMPARE(out.subItems[0].p2, sub.p2);
      QCOMPARE(out.subItems[0].p3, sub.p3);
      QCOMPARE(out.subItems[0].formulaType, sub.formulaType);
      QCOMPARE(out.sampleTypes[0].sampleType, d.sampleTypes[0].sampleType);
      QCOMPARE(out.peaks[0].peakType, d.peaks[0].peakType);
      QCOMPARE(out.curves[0].method, curve.method);
    }
  }
  void unusedDraftLibrariesAreOmittedWithStableSharedBindingIndices() {
    auto d = complete();
    TemporaryIdAllocator ids(d);
    FittingPo draft;
    draft.id = ids.next();
    draft.name = "unfinished";
    d.curves.prepend(draft);
    auto second = d.curves[1];
    second.id = ids.next();
    second.name = "second";
    second.points = {{0, 0}, {}, {1.2345678901234567, 3.25}};
    second.coefficients->scalars[0] = 2;
    d.curves.append(second);
    auto unusedRange = d.rangeProfiles[0];
    unusedRange.id = ids.next();
    unusedRange.name = "unused";
    unusedRange.ranges[0].label = "unused";
    d.rangeProfiles.prepend(unusedRange);
    auto secondRange = d.rangeProfiles[1];
    secondRange.id = ids.next();
    secondRange.name = "second";
    secondRange.ranges[0].label = "second";
    d.rangeProfiles.append(secondRange);
    for (int i = 0; i < d.bindings.size(); i += 2) {
      d.bindings[i].curveId = second.id;
      d.bindings[i].rangeProfileId = secondRange.id;
    }
    QVERIFY(validateItem(d, ValidationMode::Export));
    fluor::ItemPackage p;
    QString error;
    QVERIFY2(ItemProtoMapper::toProto(d, p, &error), qPrintable(error));
    QCOMPARE(p.fittings_size(), 2);
    QCOMPARE(p.rangeprofiles_size(), 2);
    QCOMPARE(p.bindings_size(), 30);
    for (int i = 0; i < 30; ++i) {
      QCOMPARE(p.bindings(i).subitemindex(), uint32_t(i / 6));
      QCOMPARE(p.bindings(i).samptypeindex(), uint32_t(i % 6));
      QCOMPARE(p.bindings(i).fittingindex(), uint32_t(i % 2 == 0 ? 1 : 0));
      QCOMPARE(p.bindings(i).rangeprofileindex(), uint32_t(i % 2 == 0 ? 1 : 0));
    }
    for (bool card : {false, true}) {
      QByteArray bytes;
      QVERIFY2(card ? ItemPackageCodec::encodeCard(d, 3720, bytes, &error)
                    : ItemPackageCodec::encodeQr(d, bytes, &error),
               qPrintable(error));
      ItemPo out;
      QVERIFY2(card ? ItemPackageCodec::decodeCard(bytes, out, &error)
                    : ItemPackageCodec::decodeQr(bytes, out, &error),
               qPrintable(error));
      QCOMPARE(out.curves.size(), 2);
      QCOMPARE(out.rangeProfiles.size(), 2);
      QCOMPARE(out.bindings.size(), 30);
      if (card) {
        QCOMPARE(out.curves[1].name, QStringLiteral("导入曲线 2"));
        QCOMPARE(out.rangeProfiles[1].name, QStringLiteral("导入范围 2"));
        QVERIFY(out.curves[1].points.isEmpty());
      } else {
        QCOMPARE(out.curves[0].name, d.curves[1].name);
        QCOMPARE(out.curves[1].name, second.name);
        QVERIFY(out.curves[0].points.isEmpty());
        QVERIFY(out.curves[1].points == second.points);
        QCOMPARE(out.rangeProfiles[0].name, d.rangeProfiles[1].name);
        QCOMPARE(out.rangeProfiles[1].name, secondRange.name);
      }
      for (int i = 0; i < 30; ++i) {
        const int used = i % 2 == 0 ? 1 : 0;
        QCOMPARE(out.bindings[i].curveId, out.curves[used].id);
        QCOMPARE(out.bindings[i].rangeProfileId, out.rangeProfiles[used].id);
        QCOMPARE(out.curves[used].coefficients->scalars[0],
                 used == 1 ? 2.0f : 1.0f);
        QCOMPARE(out.rangeProfiles[used].ranges[0].label,
                 used == 1 ? QString("second") : QString("normal"));
      }
    }
  }
  void customSampleOrderPreservesPackageBindingIndices() {
    auto d = complete();
    d.sampleTypes.move(1, 0);
    d.sampleTypes.move(5, 1);
    for (auto &binding : d.bindings) {
      const auto *sample = findEntityById(d.sampleTypes, binding.sampleTypeId);
      QVERIFY(sample);
      binding.calibrationFactor = 1.0 + sample->sampleType;
    }
    for (bool card : {false, true}) {
      QByteArray bytes;
      QString error;
      QVERIFY2(card ? ItemPackageCodec::encodeCard(d, 4000, bytes, &error)
                    : ItemPackageCodec::encodeQr(d, bytes, &error),
               qPrintable(error));
      ItemPo decoded;
      QVERIFY2(card ? ItemPackageCodec::decodeCard(bytes, decoded, &error)
                    : ItemPackageCodec::decodeQr(bytes, decoded, &error),
               qPrintable(error));
      QCOMPARE(decoded.sampleTypes.size(), d.sampleTypes.size());
      QCOMPARE(decoded.bindings.size(), d.bindings.size());
      for (int i = 0; i < d.sampleTypes.size(); ++i)
        QCOMPARE(decoded.sampleTypes[i].sampleType, d.sampleTypes[i].sampleType);
      for (const auto &binding : decoded.bindings) {
        const auto *sample = findEntityById(decoded.sampleTypes, binding.sampleTypeId);
        QVERIFY(sample);
        QCOMPARE(binding.calibrationFactor, 1.0 + sample->sampleType);
      }
    }
  }
  void fiveItemsSixSamplesRoundTrip() {
    auto d = complete();
    QByteArray bytes;
    QString e;
    QVERIFY2(ItemPackageCodec::encodeQr(d, bytes, &e), qPrintable(e));
    ItemPo out;
    QVERIFY2(ItemPackageCodec::decodeQr(bytes, out, &e), qPrintable(e));
    QCOMPARE(out.bindings.size(), 30);
    QCOMPARE(out.curves.size(), 1);
    QCOMPARE(out.rangeProfiles.size(), 1);
    QSet<EntityId> ids;
    ids.insert(out.id);
    for (auto &s : out.subItems)
      ids.insert(s.id);
    for (auto &s : out.sampleTypes)
      ids.insert(s.id);
    for (auto &s : out.curves)
      ids.insert(s.id);
    for (auto &s : out.rangeProfiles)
      ids.insert(s.id);
    QCOMPARE(ids.size(), 14);
    for (auto id : ids)
      QVERIFY(id < 0);
  }
  void calibrationFactorRoundTripsByBinding() {
    auto document = complete();
    constexpr double factor = 1.2345678901234567;
    document.bindings[1].calibrationFactor = factor;
    fluor::ItemPackage proto;
    QVERIFY(ItemProtoMapper::toProto(document, proto));
    QCOMPARE(proto.bindings(0).calibrationfactor(), 1.0);
    for (bool card : {false, true}) {
      QByteArray bytes;
      QString error;
      QVERIFY2(card
                   ? ItemPackageCodec::encodeCard(document, 4000, bytes, &error)
                   : ItemPackageCodec::encodeQr(document, bytes, &error),
               qPrintable(error));
      ItemPo decoded;
      QVERIFY2(card ? ItemPackageCodec::decodeCard(bytes, decoded, &error)
                    : ItemPackageCodec::decodeQr(bytes, decoded, &error),
               qPrintable(error));
      QCOMPARE(decoded.bindings.size(), 30);
      QCOMPARE(decoded.bindings[0].calibrationFactor, 1.0);
      QVERIFY(decoded.bindings[1].calibrationFactor == factor);
    }
  }
  void missingCalibrationFactorRejectsPackage() {
    const auto document = complete();
    fluor::ItemPackage proto;
    QVERIFY(ItemProtoMapper::toProto(document, proto));
    proto.mutable_bindings(0)->clear_calibrationfactor();
    ItemPo decoded = document;
    QVERIFY(!ItemProtoMapper::fromProto(proto, decoded));
    QVERIFY(decoded == document);
  }
  void byteLimits() {
    auto d = complete();
    QByteArray b;
    QString e;
    d.batchNumber = QString(20, 'b');
    QVERIFY(ItemPackageCodec::encodeQr(d, b, &e));
    d.batchNumber += 'b';
    QVERIFY(!ItemPackageCodec::encodeQr(d, b, &e));
  }
  void qrLimitAppliesToBase45AndFallbackMatchesLegacyBytes() {
    auto d = complete();
    d.curves[0].points = {{0, 0}, {}, {1.25, 2.5}};
    d.rangeProfiles[0].name = QStringLiteral("成人参考范围");
    QByteArray qr, file;
    QString error;
    bool fallback = true;
    // A large, repetitive name compresses well. Raw protobuf size alone
    // must not trigger the fallback.
    d.curves[0].name = QString(3000, 'x');
    QVERIFY2(ItemPackageCodec::encodeQr(d, qr, &error, &fallback),
             qPrintable(error));
    QVERIFY(!fallback);
    QVERIFY(ItemPackageCodec::encodeReagentFile(d, file, &error));
    QCOMPARE(qr, file);

    QRandomGenerator random(45);
    for (auto &ch : d.curves[0].name)
      ch = QChar(random.bounded(33, 127));
    QVERIFY2(ItemPackageCodec::encodeReagentFile(d, file, &error),
             qPrintable(error));
    QVERIFY(file.size() > int(calibfit::ItemLimits::max_qr_chars));
    ItemPo decoded;
    QVERIFY(!ItemPackageCodec::decodeQr(file, decoded, &error));
    QVERIFY2(ItemPackageCodec::decodeReagentFile(file, decoded, &error),
             qPrintable(error));
    QCOMPARE(decoded.curves[0].name, d.curves[0].name);
    QVERIFY(decoded.curves[0].points == d.curves[0].points);
    QCOMPARE(decoded.rangeProfiles[0].name, d.rangeProfiles[0].name);

    fluor::ItemPackage legacy;
    QVERIFY(ItemProtoMapper::toProto(d, legacy));
    legacy.clear_details();
    item_io::PcBackend backend;
    item_io::pkg::PkgCodec codec(backend);
    QVERIFY2(ItemPackageCodec::encodeQr(d, qr, &error, &fallback),
             qPrintable(error));
    QVERIFY(fallback);
    QCOMPARE(qr, QByteArray::fromStdString(codec.protoToQr(legacy)));
    QVERIFY(ItemPackageCodec::decodeQr(qr, decoded, &error));
    QCOMPARE(decoded.curves[0].name, QStringLiteral("导入曲线 1"));
    QVERIFY(decoded.curves[0].points.isEmpty());
    QCOMPARE(decoded.rangeProfiles[0].name, QStringLiteral("导入范围 1"));
    QVERIFY(ItemPackageCodec::decodeReagentFile(qr, decoded, &error));

    d.curves[0].name =
        QString(int(calibfit::ItemLimits::max_package_proto_bytes), 'x');
    QByteArray unchanged("original");
    QVERIFY(!ItemPackageCodec::encodeReagentFile(d, unchanged, &error));
    QCOMPARE(unchanged, QByteArray("original"));
    QVERIFY(ItemPackageCodec::encodeQr(d, unchanged, &error, &fallback));
    QVERIFY(fallback);
    QCOMPARE(unchanged, qr);
  }
  void malformedDetailsDoNotReplaceTheCurrentItem() {
    const auto d = complete();
    ItemPo out = d;
    fluor::ItemPackage p;
    QVERIFY(ItemProtoMapper::toProto(d, p));
    p.mutable_details()->clear_rangeprofilenames();
    QVERIFY(!ItemProtoMapper::fromProto(p, out));
    QVERIFY(out == d);
    QVERIFY(ItemProtoMapper::toProto(d, p));
    auto *curve = p.mutable_details()->mutable_curves(0);
    auto *row = curve->add_points();
    row->set_empty(true);
    row->set_response(1);
    QVERIFY(!ItemProtoMapper::fromProto(p, out));
    row->clear_empty();
    row->set_response(std::numeric_limits<double>::infinity());
    QVERIFY(!ItemProtoMapper::fromProto(p, out));
    row->set_response(0);
    for (size_t i = 0; i < calibfit::ItemLimits::max_points; ++i)
      curve->add_points();
    QVERIFY(!ItemProtoMapper::fromProto(p, out));
    QVERIFY(out == d);
  }
  void cardCapacity() {
    auto d = complete();
    QByteArray b;
    QString e;
    QVERIFY(ItemPackageCodec::encodeCard(d, 4000, b, &e));
    const auto n = b.size();
    QByteArray same = "unchanged";
    QVERIFY(!ItemPackageCodec::encodeCard(d, n + 5, same, &e));
    QCOMPARE(same, QByteArray("unchanged"));
    QVERIFY(ItemPackageCodec::encodeCard(d, n + 6, same, &e));
  }
  void mapperRejectsInvalidPayloadWithoutChangingOutput() {
    const auto original = complete();
    fluor::ItemPackage p;
    QString error;
    QVERIFY2(ItemProtoMapper::toProto(original, p, &error), qPrintable(error));
    auto out = original;
    p.mutable_item()->mutable_subitems(0)->set_formulatype(256);
    QVERIFY(!ItemProtoMapper::fromProto(p, out, &error));
    QVERIFY(out == original);
    QVERIFY(ItemProtoMapper::toProto(original, p));
    p.mutable_bindings(0)->set_fittingindex(100);
    QVERIFY(!ItemProtoMapper::fromProto(p, out, &error));
    QVERIFY(out == original);
    QVERIFY(ItemProtoMapper::toProto(original, p));
    p.mutable_item()->set_collectingpoints(UINT32_MAX);
    QVERIFY(!ItemProtoMapper::fromProto(p, out, &error));
    QVERIFY(out == original);
    QVERIFY(ItemProtoMapper::toProto(original, p));
    p.mutable_bindings(0)->set_calibrationfactor(0.0);
    QVERIFY(!ItemProtoMapper::fromProto(p, out, &error));
    QVERIFY(out == original);
  }
  void emptyBindingsAreNotSerialized() {
    auto d = complete();
    d.bindings.append(BindingPo{});
    fluor::ItemPackage p;
    QString e;
    QVERIFY2(ItemProtoMapper::toProto(d, p, &e), qPrintable(e));
    QCOMPARE(p.bindings_size(), 30);
  }
  void encodeFailureKeepsOutputs() {
    auto d = complete();
    d.bindings.clear();
    QByteArray out = "original";
    QString e;
    QVERIFY(!ItemPackageCodec::encodeQr(d, out, &e));
    QCOMPARE(out, QByteArray("original"));
    QVERIFY(!ItemPackageCodec::encodeCard(d, 4000, out, &e));
    QCOMPARE(out, QByteArray("original"));
  }
  void cardUsesItsOwnCapacityBeyondQrBudget() {
    auto d = complete();
    TemporaryIdAllocator ids(d);
    d.curves.clear();
    d.rangeProfiles.clear();
    for (int i = 0; i < 30; ++i) {
      FittingPo c;
      c.id = ids.next();
      c.name = QString("C%1").arg(i);
      c.method = qint64(calibfit::FittingAlgo::Poly);
      c.degree = 5;
      c.coefficients = calibfit::Coefficients{};
      auto &coeff = *c.coefficients;
      coeff.degree = 5;
      coeff.segment_count = 12;
      coeff.coeff_count = 6;
      for (int j = 0; j < 12; ++j) {
        coeff.segments[j].x0 = float(j) * 1.25f;
        for (int k = 0; k < 6; ++k)
          coeff.segments[j].coeffs[k] = float(i + j + k) * 0.125f;
        if (j) {
          // Keep the dense payload continuous at each segment join.
          double atJoin = 0;
          for (int k = 5; k >= 0; --k)
            atJoin = atJoin * 1.25 + coeff.segments[j - 1].coeffs[k];
          coeff.segments[j].coeffs[0] = float(atJoin);
        }
      }
      d.curves.append(c);
      RangeProfilePo r;
      r.id = ids.next();
      r.name = QString("R%1").arg(i);
      for (int j = 0; j < 6; ++j)
        r.ranges.append(
            {double(j) * 10, double(j) * 10 + 5, "0123456789", j == 2});
      d.rangeProfiles.append(r);
    }
    for (int i = 0; i < 30; ++i) {
      d.bindings[i].curveId = d.curves[i].id;
      d.bindings[i].rangeProfileId = d.rangeProfiles[i].id;
    }
    QByteArray out = "sentinel";
    QString e;
    bool fallback = true;
    QVERIFY(!ItemPackageCodec::encodeQr(d, out, &e, &fallback));
    QVERIFY(!fallback);
    QCOMPARE(out, QByteArray("sentinel"));
    QByteArray file;
    QVERIFY2(ItemPackageCodec::encodeReagentFile(d, file, &e), qPrintable(e));
    QVERIFY(file.size() > int(calibfit::ItemLimits::max_qr_chars));
    QVERIFY2(ItemPackageCodec::encodeCard(d, 3720, out, &e), qPrintable(e));
    ItemPo decoded;
    QVERIFY2(ItemPackageCodec::decodeCard(out, decoded, &e), qPrintable(e));
    QCOMPARE(decoded.curves.size(), 30);
    QCOMPARE(decoded.bindings.size(), 30);
  }
  void onlyCurrentV2FramesAccepted() {
    auto d = complete();
    QByteArray card;
    QVERIFY(ItemPackageCodec::encodeCard(d, 4000, card));
    QCOMPARE(uint8_t(card[0]) >> 5, 2);
    for (int version : {0, 1, 3, 4, 5, 6, 7}) {
      auto bad = card;
      bad[0] = char((uint8_t(bad[0]) & 31) | (version << 5));
      auto out = d;
      QVERIFY(!ItemPackageCodec::decodeCard(bad, out));
      QVERIFY(out == d);
    }
  }
  void failedDecodeKeepsOutput() {
    auto d = complete(), out = d;
    QString e;
    QByteArray b;
    QVERIFY(ItemPackageCodec::encodeQr(d, b, &e));
    for (int n = 0; n < b.size(); ++n) {
      QVERIFY(!ItemPackageCodec::decodeQr(b.left(n), out, &e));
      QVERIFY(out == d);
    }
    QVERIFY(
        !ItemPackageCodec::decodeCard(QByteArray::fromHex("ff00"), out, &e));
    QVERIFY(out == d);
  }
};
QTEST_APPLESS_MAIN(ItemPackageTest)
#include "ItemPackageTest.moc"
