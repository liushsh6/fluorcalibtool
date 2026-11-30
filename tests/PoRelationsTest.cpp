#include "database/po/ItemPo.h"
#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QTemporaryDir>
#include <QtTest>
#include <QxOrm_Impl.h>
#include <algorithm>

namespace {
ItemPo configuration() {
  auto doc = makeDefaultItemPo();
  doc.name = "relations";
  doc.code = "REL";
  doc.subItems[0].name = "Alpha";
  TemporaryIdAllocator ids(doc);
  doc.subItems.append({ids.next(), "Beta"});
  doc.sampleTypes.append({ids.next(), SampType::Serum});
  FittingPo curve;
  curve.id = ids.next();
  curve.name = "shared curve";
  curve.points = {{1, 2}, {2, 4}, {3, 6}};
  doc.curves << curve;
  curve.id = ids.next();
  curve.name = "second curve";
  curve.points = {{10, 20}, {20, 40}};
  doc.curves << curve;
  RangeProfilePo profile;
  profile.id = ids.next();
  profile.name = "second profile";
  profile.ranges = {{0, 1, "low", false}, {1, 2, "normal", true}};
  doc.rangeProfiles << profile;
  doc.bindings = {{doc.subItems[0].id, doc.sampleTypes[0].id, doc.curves[0].id,
                   doc.rangeProfiles[0].id},
                  {doc.subItems[1].id, doc.sampleTypes[0].id, doc.curves[0].id,
                   doc.rangeProfiles[0].id},
                  {doc.subItems[0].id, doc.sampleTypes[1].id, doc.curves[1].id,
                   doc.rangeProfiles[1].id}};
  doc.measurements = {{ids.next(), doc.sampleTypes[0].id, 0, "first wave"},
                      {ids.next(), doc.sampleTypes[0].id, 1, "second wave"},
                      {ids.next(), doc.sampleTypes[1].id, 0, "serum wave"}};
  return doc;
}
template <class Po> void order(QVector<Po> &values) {
  std::sort(values.begin(), values.end(),
            [](const Po &a, const Po &b) { return a.id < b.id; });
}
} // namespace

class PoRelationsTest : public QObject {
  Q_OBJECT
private slots:
  void init() { qx::QxSqlDatabase::clearAllDatabases(); }
  // Removing any of the registered configuration relations must break these
  // reads against a real repository-created database.
  void specifiedPathsReadConfiguration_data() {
    QTest::addColumn<QString>("path");
    for (const auto &path :
         {"subItems", "sampleTypes", "peaks", "curves->points",
          "rangeProfiles->ranges", "bindings",
          "measurements { samp_type_id, solub_idx }"})
      QTest::newRow(path) << QString(path);
  }
  void specifiedPathsReadConfiguration() {
    QFETCH(QString, path);
    QTemporaryDir dir;
    QString error;
    QVERIFY2(
        DatabaseInitializer::createTables(dir.filePath("relations.db"), &error),
        qPrintable(error));
    ItemRepository repo;
    const auto doc = configuration();
    SaveResult saved;
    QVERIFY2(repo.save({}, doc, saved, &error), qPrintable(error));
    auto other = configuration();
    other.name = "another reagent";
    other.code = "OTHER";
    SaveResult foreign;
    QVERIFY2(repo.save({}, other, foreign, &error), qPrintable(error));
    auto db = qx::QxSqlDatabase::getDatabase();
    ItemPo item;
    item.id = saved.document.id;
    // QxOrm Debug asserts for an unknown path; expose the missing behavior as
    // a normal assertion before asking it to execute the actual relation read.
    const auto relations =
        qx::QxClass<ItemPo>::getSingleton()->getSqlRelationX();
    QVERIFY2(relations->exist(path.section(' ', 0, 0).section("->", 0, 0)),
             qPrintable("Missing relation for read: " + path));
    const auto result = qx::dao::fetch_by_id_with_relation(path, item, &db);
    QVERIFY2(!result.isValid(), qPrintable(result.text()));
    const auto &expected = saved.document;
    if (path == "subItems") {
      order(item.subItems);
      QCOMPARE(item.subItems.size(), 2);
      QCOMPARE(item.subItems[0].name, QString("Alpha"));
      QCOMPARE(item.subItems[1].id, expected.subItems[1].id);
      QCOMPARE(item.subItems[1].itemId, item.id);
    } else if (path == "sampleTypes") {
      order(item.sampleTypes);
      QCOMPARE(item.sampleTypes.size(), 2);
      QCOMPARE(item.sampleTypes[1].sampleType, qint64(SampType::Serum));
      QCOMPARE(item.sampleTypes[1].itemId, item.id);
    } else if (path == "peaks") {
      QCOMPARE(item.peaks.size(), 2);
      for (const auto &peak : item.peaks)
        QCOMPARE(peak.itemId, item.id);
    } else if (path == "curves->points") {
      order(item.curves);
      QCOMPARE(item.curves.size(), 2);
      order(item.curves[0].points);
      order(item.curves[1].points);
      QCOMPARE(item.curves[0].points.size(), 3);
      QCOMPARE(item.curves[1].points.size(), 2);
      QCOMPARE(item.curves[0].points[2].response.toDouble(), 6.0);
      QCOMPARE(item.curves[1].points[0].concentration.toDouble(), 10.0);
      QCOMPARE(item.curves[1].points[0].curveId, expected.curves[1].id);
    } else if (path == "rangeProfiles->ranges") {
      order(item.rangeProfiles);
      QCOMPARE(item.rangeProfiles.size(), 2);
      QCOMPARE(item.rangeProfiles[0].ranges.size(), 6);
      QCOMPARE(item.rangeProfiles[1].ranges.size(), 2);
      order(item.rangeProfiles[1].ranges);
      QCOMPARE(item.rangeProfiles[1].ranges[1].label, QString("normal"));
      QCOMPARE(item.rangeProfiles[1].ranges[1].profileId,
               expected.rangeProfiles[1].id);
    } else if (path.startsWith("bindings")) {
      order(item.bindings);
      QCOMPARE(item.bindings.size(), 3);
      const auto &first = item.bindings[0];
      const auto &second = item.bindings[1];
      QVERIFY(first.subItemId && first.sampleTypeId && first.curveId &&
              first.rangeProfileId);
      QCOMPARE(first.itemId, item.id);
      QCOMPARE(first.subItemId, expected.subItems[0].id);
      QCOMPARE(second.subItemId, expected.subItems[1].id);
      QCOMPARE(first.curveId, second.curveId);
      QCOMPARE(first.rangeProfileId, second.rangeProfileId);
      QCOMPARE(item.bindings[2].sampleTypeId, expected.sampleTypes[1].id);
    } else {
      order(item.measurements);
      QCOMPARE(item.measurements.size(), 3);
      QCOMPARE(item.measurements[1].solutionIndex, 1);
      QCOMPARE(item.measurements[2].sampleTypeId, expected.sampleTypes[1].id);
      for (const auto &measurement : item.measurements) {
        QCOMPARE(measurement.itemId, item.id);
        QVERIFY(measurement.newPayload.isEmpty());
      }
    }
  }
  void removingOneSharedBindingAndShrinkingOwnedValuesKeepsOtherData() {
    QTemporaryDir dir;
    QString error;
    QVERIFY2(
        DatabaseInitializer::createTables(dir.filePath("shrink.db"), &error),
        qPrintable(error));
    ItemRepository repo;
    const auto original = configuration();
    SaveResult first;
    QVERIFY2(repo.save({}, original, first, &error), qPrintable(error));
    // Every temporary identity is published only after the graph commits.
    QCOMPARE(first.assignedIds.size(), 12);
    QCOMPARE(first.assignedIds.value(original.curves[0].id),
             first.document.curves[0].id);
    QCOMPARE(first.assignedIds.value(original.rangeProfiles[1].id),
             first.document.rangeProfiles[1].id);
    QCOMPARE(first.assignedIds.value(original.measurements[2].id),
             first.document.measurements[2].id);
    QSqlQuery guard(qx::QxSqlDatabase::getDatabase());
    QVERIFY(guard.exec(
        "CREATE TRIGGER preserve_wave BEFORE UPDATE OF raw_data ON d_raw_data "
        "BEGIN SELECT RAISE(ABORT,'waveform rewritten'); END"));
    auto next = first.document;
    next.bindings.removeFirst();
    next.curves[0].points.resize(1);
    next.rangeProfiles[0].ranges.resize(2);
    SaveResult saved;
    QVERIFY2(repo.save(first.document, next, saved, &error), qPrintable(error));
    ItemPo loaded;
    QVERIFY2(repo.load(saved.document.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == saved.document);
    QCOMPARE(loaded.bindings.size(), 2);
    QCOMPARE(loaded.bindings[0].curveId, loaded.curves[0].id);
    QCOMPARE(loaded.curves[0].name, QString("shared curve"));
    QCOMPARE(loaded.curves[0].points.size(), 1);
    QCOMPARE(loaded.rangeProfiles[0].ranges.size(), 2);
    QByteArray wave;
    QVERIFY(repo.readWaveform(loaded.measurements[0].id, wave, &error));
    QCOMPARE(wave, QByteArray("first wave"));
    // No stale owned rows survive the repository's explicit replacement policy.
    QVERIFY(guard.exec("SELECT COUNT(*) FROM d_fitt_point"));
    QVERIFY(guard.next());
    QCOMPARE(guard.value(0).toInt(), 3);
    QVERIFY(guard.exec("SELECT COUNT(*) FROM t_range"));
    QVERIFY(guard.next());
    QCOMPARE(guard.value(0).toInt(), 4);
  }
  void deletingProjectOrSampleCleansOnlyItsDependentRows_data() {
    QTest::addColumn<bool>("removeSample");
    QTest::newRow("project") << false;
    QTest::newRow("sample") << true;
  }
  void deletingProjectOrSampleCleansOnlyItsDependentRows() {
    QFETCH(bool, removeSample);
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("delete-owner.db"),
                                              &error));
    ItemRepository repo;
    SaveResult first;
    QVERIFY2(repo.save({}, configuration(), first, &error), qPrintable(error));
    const auto &base = first.document;
    const auto subId = base.subItems[0].id;
    const auto sampleId = base.sampleTypes[0].id;
    auto next = base;
    if (removeSample) {
      next.sampleTypes.removeFirst();
      next.measurements.erase(
          std::remove_if(next.measurements.begin(), next.measurements.end(),
                         [sampleId](const RawDataPo &record) {
                           return record.sampleTypeId == sampleId;
                         }),
          next.measurements.end());
    } else {
      next.subItems.removeFirst();
    }
    next.bindings.erase(
        std::remove_if(next.bindings.begin(), next.bindings.end(),
                       [&](const BindingPo &binding) {
                         return removeSample ? binding.sampleTypeId == sampleId
                                             : binding.subItemId == subId;
                       }),
        next.bindings.end());
    SaveResult saved;
    QVERIFY2(repo.save(base, next, saved, &error), qPrintable(error));
    ItemPo loaded;
    QVERIFY2(repo.load(base.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == saved.document);
    QCOMPARE(loaded.bindings.size(), 1);
    QCOMPARE(loaded.bindings[0].id, base.bindings[removeSample ? 2 : 1].id);
    QCOMPARE(loaded.curves.size(), 2);
    QCOMPARE(loaded.rangeProfiles.size(), 2);
    QCOMPARE(loaded.measurements.size(), removeSample ? 1 : 3);
    for (int i = 0; i < base.measurements.size(); ++i) {
      QByteArray wave;
      QCOMPARE(repo.readWaveform(base.measurements[i].id, wave, &error),
               !removeSample || i == 2);
    }
    QSqlQuery query(qx::QxSqlDatabase::getDatabase());
    QVERIFY(query.exec("SELECT COUNT(*) FROM d_binding"));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
  }
  void foreignBindingIdsAreRejected_data() {
    QTest::addColumn<bool>("forgedBase");
    QTest::newRow("introduced-id") << false;
    QTest::newRow("retained-foreign-id") << true;
  }
  void foreignBindingIdsAreRejected() {
    QFETCH(bool, forgedBase);
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("binding-owner.db"),
                                              &error));
    ItemRepository repo;
    SaveResult first, foreign;
    QVERIFY2(repo.save({}, configuration(), first, &error), qPrintable(error));
    auto other = configuration();
    other.name = "Other reagent";
    other.code = "OTHER";
    QVERIFY2(repo.save({}, other, foreign, &error), qPrintable(error));
    auto base = first.document;
    auto next = base;
    next.name = "Must roll back";
    next.bindings[0].id = foreign.document.bindings[0].id;
    if (forgedBase)
      base.bindings[0].id = next.bindings[0].id;
    SaveResult output;
    output.document.id = 999;
    output.assignedIds.insert(-999, 999);
    QVERIFY(!repo.save(base, next, output, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(output.document.id, EntityId(999));
    QCOMPARE(output.assignedIds.size(), 1);
    ItemPo loaded;
    QVERIFY2(repo.load(first.document.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == first.document);
    QVERIFY2(repo.load(foreign.document.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == foreign.document);
  }
  void bindingUpdateFailureRestoresDeletedParents() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(
        dir.filePath("rebind-rollback.db"), &error));
    ItemRepository repo;
    SaveResult first;
    QVERIFY2(repo.save({}, configuration(), first, &error), qPrintable(error));
    auto next = first.document;
    next.name = "Must roll back";
    for (auto &binding : next.bindings) {
      binding.curveId = next.curves[1].id;
      binding.rangeProfileId = next.rangeProfiles[1].id;
    }
    next.curves.removeFirst();
    next.rangeProfiles.removeFirst();
    QSqlQuery injection(qx::QxSqlDatabase::getDatabase());
    QVERIFY(injection.exec(
        "CREATE TRIGGER reject_binding_update BEFORE UPDATE ON d_binding "
        "BEGIN SELECT RAISE(ABORT,'binding update failed'); END"));
    SaveResult output;
    output.document.id = 999;
    QVERIFY(!repo.save(first.document, next, output, &error));
    QVERIFY2(error.contains("binding update failed"), qPrintable(error));
    QCOMPARE(output.document.id, EntityId(999));
    ItemPo loaded;
    QVERIFY2(repo.load(first.document.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == first.document);
  }
  void unchangedChildRowsKeepTheirDatabaseIds() {
    QTemporaryDir dir;
    QString error;
    QVERIFY2(
        DatabaseInitializer::createTables(dir.filePath("identity.db"), &error),
        qPrintable(error));
    ItemRepository repo;
    SaveResult first;
    QVERIFY2(repo.save({}, configuration(), first, &error), qPrintable(error));
    ItemPo base;
    QVERIFY2(repo.load(first.document.id, base, &error), qPrintable(error));
    QVERIFY(!base.peaks.isEmpty());
    QVERIFY(!base.bindings.isEmpty());
    QVERIFY(!base.curves[0].points.isEmpty());
    QVERIFY(!base.rangeProfiles[0].ranges.isEmpty());
    const auto peakId = base.peaks[0].id;
    const auto bindingId = base.bindings[0].id;
    const auto pointId = base.curves[0].points[0].id;
    const auto rangeId = base.rangeProfiles[0].ranges[0].id;
    QVERIFY(peakId > 0 && bindingId > 0 && pointId > 0 && rangeId > 0);

    QSqlQuery guard(qx::QxSqlDatabase::getDatabase());
    for (const char *table :
         {"d_peak", "d_binding", "d_fitt_point", "t_range"}) {
      const QString name = QStringLiteral("reject_replace_") + table;
      QVERIFY2(guard.exec(QStringLiteral("CREATE TRIGGER ") + name +
                          QStringLiteral(" BEFORE DELETE ON ") + table +
                          QStringLiteral(
                              " BEGIN SELECT RAISE(ABORT,'row rebuilt'); END")),
               qPrintable(guard.lastError().text()));
    }
    SaveResult unchanged;
    QVERIFY2(repo.save(base, base, unchanged, &error), qPrintable(error));
    ItemPo loaded;
    QVERIFY2(repo.load(base.id, loaded, &error), qPrintable(error));
    QCOMPARE(loaded.peaks[0].id, peakId);
    QCOMPARE(loaded.bindings[0].id, bindingId);
    QCOMPARE(loaded.curves[0].points[0].id, pointId);
    QCOMPARE(loaded.rangeProfiles[0].ranges[0].id, rangeId);

    auto modified = loaded;
    modified.curves[0].points[0].response =
        modified.curves[0].points[0].response.toDouble() + 1.0;
    modified.rangeProfiles[0].ranges[0].maxValue -= 1.0;
    modified.peaks[0].endPos += 1;
    modified.bindings[0].rangeProfileId = 0;
    SaveResult changed;
    QVERIFY2(repo.save(loaded, modified, changed, &error), qPrintable(error));
    QVERIFY2(repo.load(loaded.id, loaded, &error), qPrintable(error));
    QCOMPARE(loaded.peaks[0].id, peakId);
    QCOMPARE(loaded.bindings[0].id, bindingId);
    QCOMPARE(loaded.curves[0].points[0].id, pointId);
    QCOMPARE(loaded.rangeProfiles[0].ranges[0].id, rangeId);

    for (const char *table : {"d_peak", "d_binding", "d_fitt_point", "t_range"})
      QVERIFY2(
          guard.exec(QStringLiteral("DROP TRIGGER reject_replace_") + table),
          qPrintable(guard.lastError().text()));
    const auto remainingPointId = loaded.curves[0].points[1].id;
    const auto remainingRangeId = loaded.rangeProfiles[0].ranges[1].id;
    auto resized = loaded;
    resized.curves[0].points.removeFirst();
    resized.rangeProfiles[0].ranges.removeFirst();
    resized.rangeProfiles[0].ranges[0].isNormal = true;
    FittPointPo appendedPoint;
    appendedPoint.concentration = 100;
    appendedPoint.response = 200;
    resized.curves[0].points.append(appendedPoint);
    RangePo appendedRange;
    appendedRange.minValue = 100;
    appendedRange.maxValue = 200;
    resized.rangeProfiles[0].ranges.append(appendedRange);
    SaveResult resizedSave;
    QVERIFY2(repo.save(loaded, resized, resizedSave, &error),
             qPrintable(error));
    QVERIFY2(repo.load(loaded.id, loaded, &error), qPrintable(error));
    QCOMPARE(loaded.curves[0].points[0].id, remainingPointId);
    QCOMPARE(loaded.rangeProfiles[0].ranges[0].id, remainingRangeId);
    QVERIFY(loaded.curves[0].points.last().id > 0);
    QVERIFY(loaded.rangeProfiles[0].ranges.last().id > 0);
  }
  void legacyZeroBindingColumnsRemainUnconfigured() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(
        DatabaseInitializer::createTables(dir.filePath("legacy.db"), &error));
    ItemRepository repo;
    SaveResult saved;
    QVERIFY2(repo.save({}, configuration(), saved, &error), qPrintable(error));
    QSqlQuery legacy(qx::QxSqlDatabase::getDatabase());
    // These are the literal zero foreign keys written by the previous V2 rows.
    QVERIFY(legacy.exec("UPDATE d_binding SET fitting_id=0 WHERE id=(SELECT "
                        "MIN(id) FROM d_binding)"));
    QVERIFY(legacy.exec("UPDATE d_binding SET range_profile_id=0 WHERE "
                        "id=(SELECT MAX(id) FROM d_binding)"));
    ItemPo loaded;
    QVERIFY2(repo.load(saved.document.id, loaded, &error), qPrintable(error));
    QCOMPARE(loaded.bindings.size(), 3);
    QVERIFY(!loaded.bindings[0].curveId);
    QCOMPARE(loaded.bindings[0].rangeProfileId,
             saved.document.rangeProfiles[0].id);
    QVERIFY(!loaded.bindings[2].rangeProfileId);
    QCOMPARE(loaded.bindings[2].curveId, saved.document.curves[1].id);
    SaveResult roundTrip;
    QVERIFY2(repo.save(loaded, loaded, roundTrip, &error), qPrintable(error));
    QVERIFY(repo.load(saved.document.id, loaded, &error));
    QVERIFY(loaded == roundTrip.document);
  }
  void configurationLoadDoesNotReadWaveformBody() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("body.db"), &error));
    ItemRepository repo;
    SaveResult saved;
    QVERIFY2(repo.save({}, configuration(), saved, &error), qPrintable(error));
    QSqlQuery fixture(qx::QxSqlDatabase::getDatabase());
    // SQLite evaluates the deliberately invalid expression only when raw_data
    // is selected. A metadata-only relation read must continue to work.
    QVERIFY(fixture.exec("ALTER TABLE d_raw_data RENAME TO stored_waves"));
    QVERIFY(fixture.exec(
        "CREATE VIEW d_raw_data AS SELECT id,item_id,samp_type_id,solub_idx,"
        "abs(-9223372036854775808) AS raw_data FROM stored_waves"));
    ItemPo loaded;
    QVERIFY2(repo.load(saved.document.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == saved.document);
    QByteArray body = "untouched";
    QVERIFY(!repo.readWaveform(loaded.measurements[0].id, body, &error));
    QCOMPARE(body, QByteArray("untouched"));
  }
  void relationReadsAndSavesUseExplicitRepositoryConnection() {
    QTemporaryDir dir;
    QString error;
    const auto ownerFile = dir.filePath("explicit.db");
    QVERIFY(DatabaseInitializer::createTables(ownerFile, &error));
    const QString connectionName = "po-relations-explicit";
    {
      auto db = QSqlDatabase::addDatabase("QSQLITE", connectionName);
      db.setDatabaseName(ownerFile);
      QVERIFY(db.open());
      // A valid but empty default database catches any relation DAO that loses
      // the explicit connection while loading/saving owned points or ranges.
      qx::QxSqlDatabase::clearAllDatabases();
      QVERIFY(DatabaseInitializer::createTables(dir.filePath("default.db"),
                                                &error));
      ItemRepository explicitRepo(db), defaultRepo;
      SaveResult saved;
      QVERIFY2(explicitRepo.save({}, configuration(), saved, &error),
               qPrintable(error));
      QCOMPARE(defaultRepo.count(&error), qint64(0));
      ItemPo loaded;
      QVERIFY2(explicitRepo.load(saved.document.id, loaded, &error),
               qPrintable(error));
      QVERIFY(loaded == saved.document);
      auto next = loaded;
      next.curves[0].points.resize(1);
      next.rangeProfiles[0].ranges.resize(1);
      QVERIFY2(explicitRepo.save(loaded, next, saved, &error),
               qPrintable(error));
      QVERIFY2(explicitRepo.load(saved.document.id, loaded, &error),
               qPrintable(error));
      QVERIFY(loaded == saved.document);
      QCOMPARE(defaultRepo.count(&error), qint64(0));
      QByteArray wave;
      QVERIFY(
          explicitRepo.readWaveform(loaded.measurements[0].id, wave, &error));
      QCOMPARE(wave, QByteArray("first wave"));
    }
    QSqlDatabase::removeDatabase(connectionName);
  }
  void relationChildFailureRollsBackAndDoesNotPublishTemporaryIds() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(
        DatabaseInitializer::createTables(dir.filePath("rollback.db"), &error));
    ItemRepository repo;
    SaveResult first;
    QVERIFY2(repo.save({}, configuration(), first, &error), qPrintable(error));
    auto next = first.document;
    next.name = "changed";
    TemporaryIdAllocator ids(next);
    next.subItems.append({ids.next(), "new project"});
    next.curves[0].points = {{99, 100}};
    const auto unchanged = next;
    QSqlQuery guard(qx::QxSqlDatabase::getDatabase());
    QVERIFY(
        guard.exec("CREATE TRIGGER reject_point BEFORE INSERT ON d_fitt_point "
                   "WHEN NEW.solubility=99 BEGIN SELECT RAISE(ABORT,'relation "
                   "child failed'); END"));
    SaveResult output;
    output.document.id = 999;
    output.assignedIds.insert(-999, 999);
    QVERIFY(!repo.save(first.document, next, output, &error));
    QVERIFY2(error.contains("relation child failed"), qPrintable(error));
    QCOMPARE(output.document.id, EntityId(999));
    QCOMPARE(output.assignedIds.size(), 1);
    QCOMPARE(output.assignedIds.value(-999), EntityId(999));
    QVERIFY(next == unchanged);
    ItemPo loaded;
    QVERIFY2(repo.load(first.document.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == first.document);
  }
};
QTEST_GUILESS_MAIN(PoRelationsTest)
#include "PoRelationsTest.moc"
