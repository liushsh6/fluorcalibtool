#include <QtTest>
#include <QTemporaryDir>
#include <QxOrm_Impl.h>
#include "database/po/PeakPo.h"
#include "database/po/FittPointPo.h"

#include "database/codec/Package.hpp"
#include "database/po/BindingPo.h"
#include "database/po/NormalRange.h"
#include "database/po/RangeProfilePo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "database/po/FittingPo.h"

class NormalRangeTest : public QObject {
  Q_OBJECT

  static RangeProfilePtr profile(const ItemPtr &owner) {
    auto result = QSharedPointer<RangeProfilePo>::create();
    result->m_id = -1;
    result->m_name = QStringLiteral("Normal");
    result->m_itemPtr = owner;
    for (int index = 0; index < 3; ++index) {
      auto range = QSharedPointer<RangePo>::create();
      range->m_id = -1;
      range->m_rangeProfilePtr = result;
      range->m_minValue = index * 10;
      range->m_maxValue = (index + 1) * 10;
      range->m_isNormal = index == 0;
      result->m_rangePtrVect.append(range);
    }
    return result;
  }

  static ItemPtr makeItem() {
    auto item = QSharedPointer<ItemPo>::create();
    item->m_id = -1;
    item->m_serialNumber = 1;
    item->m_collectingPoints = 600;

    for (int index = 0; index < 2; ++index) {
      auto sub = QSharedPointer<SubItemPo>::create();
      sub->m_id = -1;
      sub->m_name = QStringLiteral("Target%1").arg(index);
      sub->m_itemPtr = item;
      item->m_subItemPtrVect.append(sub);
    }
    auto sample = QSharedPointer<SampTypePo>::create();
    sample->m_id = -1;
    sample->m_itemPtr = item;
    sample->m_sampType = SampType::WholeBlood;
    item->m_sampTypePtrVect.append(sample);

    item->m_rangeProfilePtrVect.append(profile(item));
    calibfit::PcModelAdapter adapter;
    if (!adapter.fit(calibfit::FittingAlgo::Linear,
                     {0, 10, 20}, {0, 5, 10}))
      return {};
    auto fit = QSharedPointer<FittingPo>::create();
    fit->m_id = -1;
    fit->m_name = QStringLiteral("Curve");
    fit->m_itemPtr = item;
    if (!fit->fromCalibModel(adapter)) return {};
    item->m_fittingPtrVect.append(fit);

    for (const auto &sub : item->m_subItemPtrVect) {
      auto binding = QSharedPointer<BindingPo>::create();
      binding->m_id = -1;
      binding->m_itemPtr = item;
      binding->m_subItemPtr = sub;
      binding->m_sampTypePtr = sample;
      binding->m_fittingPtr = fit;
      binding->m_rangeProfilePtr = item->m_rangeProfilePtrVect.first();
      item->m_bindingPtrVect.append(binding);
    }
    return item;
  }

private slots:
  void rejectsSeventhReferenceRange() {
    auto item = makeItem();
    QVERIFY(item);
    auto profile = item->m_rangeProfilePtrVect.first();
    auto &ranges = profile->m_rangePtrVect;
    while (ranges.size() < 7) {
      auto range = QSharedPointer<RangePo>::create();
      range->m_id = -1;
      range->m_rangeProfilePtr = profile;
      range->m_minValue = ranges.size() * 10.0f;
      range->m_maxValue = (ranges.size() + 1) * 10.0f;
      ranges.append(range);
    }
    QVERIFY(!normal_range::isValid(ranges));
    item_io::QtPackage codec;
    item_io::ProtoMessage packet;
    QVERIFY(!codec.toProto(item, item->m_fittingPtrVect, packet));
  }

  void normalSelectionAllowsMultiple() {
    auto item = makeItem();
    QVERIFY(item);
    const auto ranges = item->m_rangeProfilePtrVect.first()->m_rangePtrVect;
    QCOMPARE(normal_range::count(ranges), 1);
    QVERIFY(normal_range::setChecked(ranges, 2, true));
    QCOMPARE(normal_range::count(ranges), 2);
    QVERIFY(ranges.at(0)->m_isNormal);
    QVERIFY(ranges.at(2)->m_isNormal);
    QVERIFY(normal_range::isValid(ranges));
    QVERIFY(normal_range::setChecked(ranges, 0, false));
    QCOMPARE(normal_range::count(ranges), 1);
    QVERIFY(!normal_range::setChecked(ranges, 2, false));
    QVERIFY(!normal_range::setChecked(ranges, 3, true));
    QVERIFY(normal_range::isValid(ranges));
  }

  void sqliteRoundTripPreservesSharedReferences() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    auto *db = qx::QxSqlDatabase::getSingleton();
    db->setDriverName("QSQLITE");
    db->setDatabaseName(directory.filePath(QStringLiteral("range-v2.db")));
    QVERIFY(!qx::dao::create_table<ItemPo>().isValid());
    QVERIFY(!qx::dao::create_table<SubItemPo>().isValid());
    QVERIFY(!qx::dao::create_table<SampTypePo>().isValid());
    QVERIFY(!qx::dao::create_table<PeakPo>().isValid());
    QVERIFY(!qx::dao::create_table<FittingPo>().isValid());
    QVERIFY(!qx::dao::create_table<FittPointPo>().isValid());
    QVERIFY(!qx::dao::create_table<RangeProfilePo>().isValid());
    QVERIFY(!qx::dao::create_table<RangePo>().isValid());
    QVERIFY(!qx::dao::create_table<BindingPo>().isValid());

    const auto source = makeItem();
    QVERIFY(source);
    const auto error = qx::dao::save_with_relation_recursive(source);
    QVERIFY2(!error.isValid(), qPrintable(error.text()));
    QVERIFY(source->m_id > 0);

    auto reloaded = QSharedPointer<ItemPo>::create();
    reloaded->m_id = source->m_id;
    const auto readError = qx::dao::fetch_by_id_with_all_relation(reloaded);
    QVERIFY2(!readError.isValid(), qPrintable(readError.text()));
    QCOMPARE(reloaded->m_bindingPtrVect.size(), 2);
    QCOMPARE(reloaded->m_rangeProfilePtrVect.size(), 1);
    auto &profile = reloaded->m_rangeProfilePtrVect.first();
    const auto detailError = qx::dao::fetch_by_id_with_all_relation(profile);
    QVERIFY2(!detailError.isValid(), qPrintable(detailError.text()));
    QCOMPARE(profile->m_rangePtrVect.size(), 3);
    QCOMPARE(reloaded->m_bindingPtrVect.at(0)->m_rangeProfilePtr->m_id,
             profile->m_id);
    QCOMPARE(reloaded->m_bindingPtrVect.at(1)->m_rangeProfilePtr->m_id,
             profile->m_id);
  }

  void sharedProfileAndValidationRoundTrip() {
    auto item = makeItem();
    QVERIFY(item);
    item_io::QtPackage codec;
    item_io::ProtoMessage packet;
    QVERIFY(codec.toProto(item, item->m_fittingPtrVect, packet));
    QCOMPARE(packet.bindings_size(), 2);
    QCOMPARE(packet.rangeprofiles_size(), 1);
    QCOMPARE(packet.bindings(0).rangeprofileindex(), 0u);
    QCOMPARE(packet.bindings(1).rangeprofileindex(), 0u);
    ItemPtr imported;
    QVector<FittingPtr> importedFits;
    QVERIFY(codec.fromProto(packet, imported, importedFits));
    QCOMPARE(imported->m_rangeProfilePtrVect.size(), 1);
    QVERIFY(imported->m_bindingPtrVect.at(0)->m_rangeProfilePtr ==
            imported->m_bindingPtrVect.at(1)->m_rangeProfilePtr);
    auto &importedRanges = imported->m_rangeProfilePtrVect.first()->m_rangePtrVect;
    importedRanges.at(1)->m_isNormal = true;
    QVERIFY(codec.toProto(imported, importedFits, packet));
    ItemPtr secondImport;
    QVector<FittingPtr> secondFits;
    QVERIFY(codec.fromProto(packet, secondImport, secondFits));
    QCOMPARE(normal_range::count(secondImport->m_rangeProfilePtrVect.first()->m_rangePtrVect), 2);
    importedRanges.at(1)->m_isNormal = false;
    imported->m_rangeProfilePtrVect.first()->m_rangePtrVect.first()->m_isNormal = false;
    QVERIFY(!codec.toProto(imported, importedFits, packet));
    imported->m_rangeProfilePtrVect.first()->m_rangePtrVect.first()->m_isNormal = true;
    imported->m_bindingPtrVect.first()->m_rangeProfilePtr.clear();
    QVERIFY(!codec.toProto(imported, importedFits, packet));
  }
};

QTEST_GUILESS_MAIN(NormalRangeTest)
#include "NormalRangeTest.moc"
