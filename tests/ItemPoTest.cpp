#include "database/po/ItemPo.h"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/item/ItemValidation.h"
#include <QtTest>

class ItemPoTest : public QObject {
  Q_OBJECT
private slots:
  void temporaryIdsAreDistinct() {
    auto document = makeDefaultItemPo();
    TemporaryIdAllocator ids(document);
    const auto first = ids.next();
    const auto second = ids.next();
    QVERIFY(first < 0);
    QCOMPARE(second, first - 1);
    QVERIFY(first != document.id);
    document.curves.append(FittingPo{first});
    TemporaryIdAllocator resumed(document);
    QCOMPARE(resumed.next(), first - 1);
  }
  void documentCopyIsIndependent() {
    auto original = makeDefaultItemPo();
    original.curves.append(FittingPo{-100});
    original.curves[0].points.append({1, 2});
    auto edited = original;
    edited.curves[0].points[0].response = 99;
    QCOMPARE(original.curves[0].points[0].response, 2.0);
    QVERIFY(edited != original);
  }
  void bindingCopyHasIndependentScalarReferences() {
    auto base = makeDefaultItemPo();
    TemporaryIdAllocator ids(base);
    FittingPo curve;
    curve.id = ids.next();
    curve.name = QStringLiteral("baseline");
    base.curves.append(curve);
    base.bindings.append(
        {base.subItems.first().id, base.sampleTypes.first().id, curve.id, 0});
    auto working = base;
    working.bindings.first().curveId = 0;
    QCOMPARE(base.bindings.first().curveId, curve.id);
    QVERIFY(base != working);
    QVERIFY(validateItem(working).isValid());
  }
  void defaultReferenceRangesRetainBusinessDefaults() {
    const auto document = makeDefaultItemPo();
    QCOMPARE(document.rangeProfiles.size(), 1);
    const auto &profile = document.rangeProfiles[0];
    QCOMPARE(profile.name, QString::fromUtf8("默认参考范围"));
    QCOMPARE(profile.ranges.size(), 6);
    for (int i = 0; i < 6; ++i) {
      QCOMPARE(profile.ranges[i].minValue, double(i * 10));
      QCOMPARE(profile.ranges[i].maxValue, double((i + 1) * 10));
      QCOMPARE(profile.ranges[i].isNormal, i == 0);
    }
    QVERIFY(document.curves.isEmpty());
    QVERIFY(document.bindings.isEmpty());
    QVERIFY(validateItem(document).isValid());
  }
  void coefficientsLoadWithoutSerialization() {
    calibfit::Coefficients coefficients{};
    coefficients.scalar_count = 2;
    coefficients.scalars[0] = 2;
    coefficients.scalars[1] = 3;
    calibfit::CalibEngine engine;
    QVERIFY(engine.load(calibfit::FittingAlgo::Linear, coefficients));
    QCOMPARE(engine.forward(4), 11.0);
    coefficients.scalars[0] = 9;
    QCOMPARE(engine.forward(4), 11.0);
    calibfit::PcModelAdapter adapter;
    QVERIFY(
        adapter.create(calibfit::FittingAlgo::Linear, engine.coefficients()));
    QCOMPARE(adapter.inverse(11), 4.0);
    QCOMPARE(adapter.coefficients().scalars[0], 2.0f);
  }
  void invalidCoefficientLoadKeepsPreviousModel() {
    calibfit::PcModelAdapter adapter;
    QVERIFY(adapter.fit(calibfit::FittingAlgo::Linear, {0, 1, 2}, {3, 5, 7}));
    const double original = adapter.forward(0.5);
    const double originalCorrelation = adapter.calculate_deviation_r();
    calibfit::Coefficients invalid{};
    QVERIFY(!adapter.create(calibfit::FittingAlgo::Linear, invalid));
    QCOMPARE(adapter.forward(0.5), original);
    QCOMPARE(adapter.calculate_deviation_r(), originalCorrelation);
    invalid = adapter.coefficients();
    QVERIFY(!adapter.create(static_cast<calibfit::FittingAlgo>(99), invalid));
    QCOMPARE(adapter.forward(0.5), original);
  }
  void defaultDocumentIsValidDraft() {
    const auto document = makeDefaultItemPo();
    QVERIFY(validateItem(document, ValidationMode::Draft).isValid());
    QVERIFY(!validateItem(document, ValidationMode::Export).isValid());
  }
};
QTEST_APPLESS_MAIN(ItemPoTest)
#include "ItemPoTest.moc"
