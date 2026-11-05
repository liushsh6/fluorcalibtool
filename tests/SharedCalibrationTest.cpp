#include <QtTest>
#include <cmath>
#include "database/codec/Package.hpp"
#include "database/codec/QxOrmAdapter.hpp"
#include "database/po/BindingPo.h"
#include "database/po/RangePo.h"
#include "database/po/RangeProfilePo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "database/po/FittingPo.h"
#include "database/store/ItemValidator.hpp"
#include "database/po/FittPointPo.h"
#include "database/show/ItemInfoHtmlRenderer.h"

class SharedCalibrationTest : public QObject {
  Q_OBJECT
  static ItemPtr makeItem() {
    auto item = QSharedPointer<ItemPo>::create();
    item->m_id = -1;
    item->m_name = QStringLiteral("Five-target");
    item->m_code = QStringLiteral("FC");
    item->m_batchNumber = QStringLiteral("B1");
    item->m_collectingPoints = 600;
    item->m_serialNumber = 1;

    for (int i = 0; i < 5; ++i) {
      auto sub = QSharedPointer<SubItemPo>::create();
      sub->m_id = -1;
      sub->m_itemPtr = item;
      sub->m_name = QStringLiteral("Target%1").arg(i + 1);
      item->m_subItemPtrVect.append(sub);
    }
    for (auto kind : {SampType::WholeBlood, SampType::Serum}) {
      auto sample = QSharedPointer<SampTypePo>::create();
      sample->m_id = -1;
      sample->m_itemPtr = item;
      sample->m_sampType = kind;
      item->m_sampTypePtrVect.append(sample);
    }
    auto model = calibfit::PcModelAdapter();
    model.setDomain(0, 100);
    if (!model.fit(calibfit::FittingAlgo::Linear, {0, 10, 20}, {0, 5, 10}))
      return {};
    auto fit = QSharedPointer<FittingPo>::create();
    fit->m_id = -1;
    fit->m_name = QStringLiteral("Curve A");
    fit->m_itemPtr = item;
    if (!fit->fromCalibModel(model)) return {};
    item->m_fittingPtrVect.append(fit);

    // Two independently reusable range profiles, each shared by five projects.
    for (int i = 0; i < 2; ++i) {
      auto profile = QSharedPointer<RangeProfilePo>::create();
      profile->m_id = -1;
      profile->m_itemPtr = item;
      profile->m_name = QStringLiteral("Range %1").arg(i + 1);
      auto normal = QSharedPointer<RangePo>::create();
      normal->m_id = -1;
      normal->m_rangeProfilePtr = profile;
      normal->m_minValue = i == 0 ? 1 : 4;
      normal->m_maxValue = 100;
      normal->m_isNormal = true;
      profile->m_rangePtrVect.append(normal);
      item->m_rangeProfilePtrVect.append(profile);
    }

    for (const auto &sub : item->m_subItemPtrVect) {
      for (const auto &sample : item->m_sampTypePtrVect) {
        auto binding = QSharedPointer<BindingPo>::create();
        binding->m_id = -1;
        binding->m_itemPtr = item;
        binding->m_subItemPtr = sub;
        binding->m_sampTypePtr = sample;
        binding->m_fittingPtr = fit;
        binding->m_rangeProfilePtr =
            item->m_rangeProfilePtrVect.at(sample->m_sampType == SampType::Serum ? 1 : 0);
        item->m_bindingPtrVect.append(binding);
      }
    }
    return item;
  }
private slots:
  void fittingPointsRetainVectorOrderAndIdentity() {
    auto fit = QSharedPointer<FittingPo>::create();
    fit->setCalibData({10.0, 20.0, 30.0}, {1.0, 2.0, 3.0});
    QCOMPARE(fit->m_fittingPointVect.size(), 3);
    for (const auto &point : fit->m_fittingPointVect) {
      QVERIFY(point);
      QCOMPARE(point->m_id, -1L);
    }
    // Existing database IDs, rather than a removed sort-order column,
    // identify points when their values are updated.
    fit->m_fittingPointVect.at(0)->m_id = 7;
    fit->m_fittingPointVect.at(1)->m_id = 9;
    fit->setCalibData({12.0, 22.0}, {1.2, 2.2});
    QCOMPARE(fit->m_fittingPointVect.size(), 2);
    QCOMPARE(fit->m_fittingPointVect.at(0)->m_id, 7L);
    QCOMPARE(fit->m_fittingPointVect.at(1)->m_id, 9L);

    std::vector<double> concentrations, reactions;
    fit->getCalibData(concentrations, reactions);
    QCOMPARE(static_cast<int>(concentrations.size()), 2);
    QCOMPARE(static_cast<int>(reactions.size()), 2);
    QCOMPARE(concentrations[0], 12.0);
    QCOMPARE(reactions[0], 1.2);
    QCOMPARE(concentrations[1], 22.0);
    QCOMPARE(reactions[1], 2.2);
  }

  void htmlReportShowsSharedCurveAndIndependentBindings() {
    auto item = makeItem();
    QVERIFY(item);
    const QString html = ItemInfoHtmlRenderer::buildHtml(item);
    QVERIFY(html.contains(QStringLiteral("Curve A")));
    QVERIFY(html.contains(QStringLiteral("Target1")));
    QVERIFY(!html.contains(QStringLiteral("浓度倍率")));
    QVERIFY(html.contains(QStringLiteral("拟合曲线库")));
    item->m_bindingPtrVect.removeLast();
    const QString incomplete = ItemInfoHtmlRenderer::buildHtml(item);
    QVERIFY(incomplete.contains(QStringLiteral("未绑定")));
  }
  void oneCurveForTenCombinations() {
    auto item = makeItem();
    QVERIFY(item);
    item_io::QtPackage codec;
    item_io::ProtoMessage proto;
    QVERIFY(codec.toProto(item, item->m_fittingPtrVect, proto));
    QCOMPARE(proto.fittings_size(), 1);
    QCOMPARE(proto.bindings_size(), 10);
    QCOMPARE(proto.item().subitems_size(), 5);
    QCOMPARE(proto.item().samptypes_size(), 2);
    QCOMPARE(proto.bindings(1).fittingindex(), 0u);
    QCOMPARE(proto.rangeprofiles_size(), 2);
    QCOMPARE(proto.bindings(0).rangeprofileindex(), 0u);
    QCOMPARE(proto.bindings(1).rangeprofileindex(), 1u);
    QCOMPARE(proto.rangeprofiles(0).ranges(0).minvalue(), 1.0f);
    QVERIFY(proto.rangeprofiles(0).ranges(0).isnormal());
    QCOMPARE(proto.rangeprofiles(1).ranges(0).minvalue(), 4.0f);
    QVERIFY(proto.fittings(0).has_coefficients());
    QByteArray qr, card;
    QVERIFY(codec.toQrBytes(item, item->m_fittingPtrVect, qr));
    QVERIFY(codec.toCardBytes(item, item->m_fittingPtrVect, card));
    QVERIFY(qr.size() < 2048);
    ItemPtr decoded;
    QVector<FittingPtr> curves;
    QVERIFY(codec.fromQrBytes(qr, decoded, curves));
    QCOMPARE(curves.size(), 1);
    QCOMPARE(decoded->m_bindingPtrVect.size(), 10);
    QCOMPARE(decoded->m_bindingPtrVect[0]->m_rangeProfilePtr->m_rangePtrVect[0]->m_minValue, 1.0f);
    QCOMPARE(decoded->m_bindingPtrVect[1]->m_rangeProfilePtr->m_rangePtrVect[0]->m_minValue, 4.0f);
    QVERIFY(decoded->m_bindingPtrVect[0]->m_rangeProfilePtr ==
            decoded->m_bindingPtrVect[2]->m_rangeProfilePtr);
    ItemPtr decodedCard;
    QVector<FittingPtr> cardCurves;
    QVERIFY(codec.fromCardBytes(card, decodedCard, cardCurves));
    QCOMPARE(cardCurves.size(), 1);
    QCOMPARE(decodedCard->m_bindingPtrVect.size(), 10);
  }
  void partialBindingsSaveAsDraftsButCannotExport() {
    auto item = makeItem();
    QVERIFY(item);
    item_io::QtPackage codec;
    item_io::ProtoMessage proto;
    auto &binding = item->m_bindingPtrVect[0];

    binding->m_rangeProfilePtr.clear();
    QVERIFY(ItemValidator::check(item).isEmpty());
    QVERIFY(!codec.toProto(item, item->m_fittingPtrVect, proto));
    const QString fitOnlyHtml = ItemInfoHtmlRenderer::buildHtml(item);
    QVERIFY(fitOnlyHtml.contains(QStringLiteral("Curve A")));
    QVERIFY(fitOnlyHtml.contains(QStringLiteral("未选择")));

    binding->m_rangeProfilePtr = item->m_rangeProfilePtrVect.first();
    binding->m_fittingPtr.clear();
    QVERIFY(ItemValidator::check(item).isEmpty());
    QVERIFY(!codec.toProto(item, item->m_fittingPtrVect, proto));

    binding->m_fittingPtr = item->m_fittingPtrVect.first();
    QVERIFY(ItemValidator::check(item).isEmpty());
    QVERIFY(codec.toProto(item, item->m_fittingPtrVect, proto));
  }

  void incompleteOrInvalidBindingIsRejected() {
    auto item = makeItem();
    QVERIFY(item);
    item_io::QtPackage codec;
    item_io::ProtoMessage proto;
    auto &first = item->m_bindingPtrVect[0];
    item->m_rangeProfilePtrVect[0]->m_rangePtrVect[0]->m_isNormal = false;
    QVERIFY(!codec.toProto(item, item->m_fittingPtrVect, proto));
    item->m_rangeProfilePtrVect[0]->m_rangePtrVect[0]->m_isNormal = true;
    first->m_rangeProfilePtr.clear();
    QVERIFY(!codec.toProto(item, item->m_fittingPtrVect, proto));
    first->m_rangeProfilePtr = item->m_rangeProfilePtrVect[0];
    first->m_fittingPtr.clear();
    QVERIFY(!codec.toProto(item, item->m_fittingPtrVect, proto));
    first->m_fittingPtr = item->m_fittingPtrVect[0];
    item->m_bindingPtrVect.removeLast();
    QVERIFY(!codec.toProto(item, item->m_fittingPtrVect, proto));
    QByteArray qr;
    QVERIFY(!codec.toQrBytes(item, item->m_fittingPtrVect, qr));
  }
};
QTEST_GUILESS_MAIN(SharedCalibrationTest)
#include "SharedCalibrationTest.moc"
