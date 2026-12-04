#include "database/store/ItemRepository.h"
#include "database/store/DatabaseInitializer.hpp"
#include <QFile>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>
#include <QxOrm.h>
#include <algorithm>
class ItemRepositoryTest : public QObject {
  Q_OBJECT
private slots:
  void init() { qx::QxSqlDatabase::clearAllDatabases(); }
  void archivesKeepResearchDataAndSeparateBackup() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("active.db"), &error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    doc.code = "Archive"; doc.name = "Archive"; doc.batchNumber = "B";
    doc.rangeProfiles[0].ranges[0].tag = QStringLiteral("成人");
    TemporaryIdAllocator ids(doc);
    FittingPo curve;
    curve.id = ids.next(); curve.name = "Draft curve"; curve.points = {{1, 2}, {2, 3}};
    doc.curves.append(curve);
    doc.bindings.append({doc.subItems[0].id, doc.sampleTypes[0].id, curve.id, doc.rangeProfiles[0].id});
    doc.measurements.append({ids.next(), doc.sampleTypes[0].id, 0, "wave"});
    SaveResult saved;
    QVERIFY2(repo.save({}, doc, saved, &error), qPrintable(error));
    const auto project = dir.filePath("a.fprj"), backup = dir.filePath("a.fbak");
    QVERIFY2(repo.exportProject(saved.document.id, project, &error), qPrintable(error));
    QVERIFY2(repo.backupDatabase(backup, &error), qPrintable(error));
    ItemPo imported;
    QVERIFY(!ItemRepository::importProject(backup, imported, &error));
    QVERIFY(!repo.restoreDatabase(project, &error));
    QVERIFY2(ItemRepository::importProject(project, imported, &error), qPrintable(error));
    QVERIFY(imported.id < 0);
    QCOMPARE(imported.curves[0].points.size(), 2);
    QCOMPARE(imported.rangeProfiles[0].ranges[0].tag, QStringLiteral("成人"));
    QCOMPARE(imported.measurements[0].newPayload, QByteArray("wave"));
    QCOMPARE(imported.bindings[0].curveId, imported.curves[0].id);
    QCOMPARE(imported.bindings[0].sampleTypeId, imported.sampleTypes[0].id);
    imported.code = "Copy"; imported.name = "Copy";
    SaveResult copy;
    QVERIFY2(repo.save({}, imported, copy, &error), qPrintable(error));
    QCOMPARE(repo.count(), qint64(2));
    QVERIFY2(repo.restoreDatabase(backup, &error), qPrintable(error));
    QCOMPARE(repo.count(), qint64(1));
    QByteArray wave;
    QVERIFY(repo.readWaveform(saved.document.measurements[0].id, wave, &error));
    QCOMPARE(wave, QByteArray("wave"));
  }
  void foreignIdentitiesAreRejectedBeforeWrites_data() {
    QTest::addColumn<int>("category");
    QTest::addColumn<bool>("forgedBase");
    for (int i = 0; i < 5; ++i)
      for (bool forged : {false, true})
        QTest::newRow(
            qPrintable(QString::number(i) + (forged ? "-base" : "-working")))
            << i << forged;
  }
  void foreignIdentitiesAreRejectedBeforeWrites() {
    QFETCH(int, category);
    QFETCH(bool, forgedBase);
    QTemporaryDir dir;
    QString error;
    QVERIFY(
        DatabaseInitializer::createTables(dir.filePath("owners.db"), &error));
    ItemRepository repo;
    auto create = [&](QString name) {
      auto doc = makeDefaultItemPo();
      doc.name = name;
      doc.code = name;
      TemporaryIdAllocator ids(doc);
      FittingPo curve;
      curve.id = ids.next();
      curve.name = "curve";
      curve.points = {{1, 2}, {2, 3}};
      doc.curves << curve;
      doc.measurements.append({ids.next(), doc.sampleTypes[0].id, 0, "wave"});
      doc.bindings.append({doc.subItems[0].id, doc.sampleTypes[0].id, curve.id,
                           doc.rangeProfiles[0].id});
      SaveResult result;
      if (!repo.save({}, doc, result, &error))
        return ItemPo{};
      return result.document;
    };
    auto a = create("A"), b = create("B");
    QVERIFY(a.id > 0);
    QVERIFY(b.id > 0);
    auto base = a, working = a;
    working.name = "CHANGED";
    auto substitute = [&](auto &values, const auto &foreign) {
      values.append(foreign[0]);
    };
    auto &target = forgedBase ? base : working;
    switch (category) {
    case 0:
      substitute(target.subItems, b.subItems);
      break;
    case 1:
      target.sampleTypes.append({b.sampleTypes[0].id, SampType::Serum});
      break;
    case 2: {
      auto value = b.curves[0];
      value.name = "foreign";
      target.curves << value;
      break;
    }
    case 3: {
      auto value = b.rangeProfiles[0];
      value.name = "foreign";
      target.rangeProfiles << value;
      break;
    }
    case 4: {
      auto value = b.measurements[0];
      value.sampleTypeId = a.sampleTypes[0].id;
      target.measurements << value;
      break;
    }
    }
    QSqlQuery guard(qx::QxSqlDatabase::getDatabase());
    QVERIFY(
        guard.exec("CREATE TRIGGER guard_first_write BEFORE UPDATE ON t_item "
                   "BEGIN SELECT RAISE(ABORT,'write-before-guard'); END"));
    SaveResult output;
    output.document.id = 999;
    QVERIFY(!repo.save(base, working, output, &error));
    QVERIFY(!error.contains("write-before-guard"));
    QCOMPARE(output.document.id, EntityId(999));
    QVERIFY(!error.isEmpty());
    ItemPo loaded;
    QVERIFY(repo.load(a.id, loaded, &error));
    QVERIFY(loaded == a);
    QVERIFY(repo.load(b.id, loaded, &error));
    QVERIFY(loaded == b);
  }
  void duplicateLookupAndOverwriteKeepReagentIdentity() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("import.db"), &error));
    ItemRepository repo;

    auto firstItem = makeDefaultItemPo();
    firstItem.code = "Import";
    firstItem.name = "Original";
    firstItem.batchNumber = "B2026";
    TemporaryIdAllocator ids(firstItem);
    firstItem.measurements.append(
        {ids.next(), firstItem.sampleTypes[0].id, 0, "saved waveform"});
    SaveResult first;
    QVERIFY2(repo.save({}, firstItem, first, &error), qPrintable(error));

    auto secondItem = makeDefaultItemPo();
    secondItem.code = "Other";
    secondItem.name = "Second";
    secondItem.batchNumber = "B2026";
    SaveResult second;
    QVERIFY2(repo.save({}, secondItem, second, &error), qPrintable(error));

    EntityId found = -1;
    QVERIFY(repo.findDuplicate("Import", "Unknown", "B2026", found, &error));
    QCOMPARE(found, first.document.id);
    QVERIFY(repo.findDuplicate("Unknown", "Second", "B2026", found, &error));
    QCOMPARE(found, second.document.id);
    QVERIFY(repo.findDuplicate("Import", "Original", "OTHER", found, &error));
    QCOMPARE(found, EntityId(0));
    QVERIFY(!repo.findDuplicate("Import", "Second", "B2026", found, &error));
    QCOMPARE(found, EntityId(0));
    QVERIFY(!error.isEmpty());

    // Full import replacement must keep the parent ID and remove stale scans.
    auto replacement = makeDefaultItemPo();
    replacement.id = first.document.id;
    replacement.code = "Import";
    replacement.name = "Replaced";
    replacement.batchNumber = "B2026";
    replacement.incubationTime = 77;
    SaveResult updated;
    QVERIFY2(repo.save(first.document, replacement, updated, &error),
             qPrintable(error));
    QCOMPARE(updated.document.id, first.document.id);
    QCOMPARE(repo.count(), qint64(2));
    ItemPo loaded;
    QVERIFY2(repo.load(first.document.id, loaded, &error), qPrintable(error));
    QCOMPARE(loaded.name, QString("Replaced"));
    QCOMPARE(loaded.incubationTime, qint64(77));
    QVERIFY(loaded.measurements.isEmpty());
    QCOMPARE(loaded.subItems.size(), replacement.subItems.size());
    QVERIFY(repo.load(second.document.id, loaded, &error));
    QCOMPARE(loaded.name, QString("Second"));
  }
  void duplicateCheckBelongsToSaveTransaction() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("duplicate.db"),
                                              &error));
    ItemRepository repo;
    auto a = makeDefaultItemPo();
    a.name = "A";
    a.code = "CA";
    a.batchNumber = "B";
    SaveResult first;
    QVERIFY(repo.save({}, a, first, &error));
    SaveResult output;
    auto b = makeDefaultItemPo();
    b.name = "B";
    b.code = "CA";
    b.batchNumber = "B";
    QVERIFY(!repo.save({}, b, output, &error));
    QCOMPARE(repo.count(), qint64(1));
    b.code = "CB";
    b.name = "A";
    QVERIFY(!repo.save({}, b, output, &error));
    b.batchNumber = "OTHER";
    QVERIFY(repo.save({}, b, output, &error));
    auto changed = output.document;
    changed.batchNumber = "B";
    QVERIFY(!repo.save(output.document, changed, first, &error));
    QVERIFY(repo.save(output.document, output.document, first, &error));
  }
  void hiddenSchemaConstraintsAreRejected_data() {
    QTest::addColumn<QString>("constraint");
    QTest::newRow("check") << QString(", CHECK(serial_number = 0)");
    QTest::newRow("unique") << QString(", UNIQUE(name)");
    QTest::newRow("default") << QString("default");
  }
  void hiddenSchemaConstraintsAreRejected() {
    QFETCH(QString, constraint);
    QTemporaryDir dir;
    QString error;
    auto file = dir.filePath("schema.db");
    QVERIFY(DatabaseInitializer::createTables(file, &error));
    QSqlQuery query(qx::QxSqlDatabase::getDatabase());
    QVERIFY(query.exec("SELECT sql FROM sqlite_master WHERE name='t_item'"));
    QVERIFY(query.next());
    auto ddl = query.value(0).toString();
    QVERIFY(query.exec("DROP TABLE t_item"));
    if (constraint == "default")
      ddl.replace("serial_number INTEGER", "serial_number INTEGER DEFAULT 7");
    else
      ddl.insert(ddl.lastIndexOf(')'), constraint);
    QVERIFY2(query.exec(ddl), qPrintable(query.lastError().text()));
    QFile source(file);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto before = source.readAll();
    source.close();
    QVERIFY(!DatabaseInitializer::createTables(file, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), before);
  }
  void sampleOrderRoundTrip_data() {
    QTest::addColumn<bool>("moveNewSample");
    QTest::addColumn<bool>("injectedFailure");
    QTest::newRow("existing") << false << false;
    QTest::newRow("new-before-existing") << true << false;
    QTest::newRow("rollback") << false << true;
  }
  void sampleOrderRoundTrip() {
    QFETCH(bool, moveNewSample);
    QFETCH(bool, injectedFailure);
    QTemporaryDir dir;
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(dir.filePath("sample-order.db"),
                                               &error), qPrintable(error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    TemporaryIdAllocator ids(doc);
    doc.sampleTypes.append({ids.next(), SampType::Serum});
    FittingPo curve;
    curve.id = ids.next();
    curve.name = "Curve";
    doc.curves.append(curve);
    for (int i = 0; i < doc.sampleTypes.size(); ++i) {
      const auto sample = doc.sampleTypes[i].id;
      doc.bindings.append({doc.subItems[0].id, sample, curve.id,
                           doc.rangeProfiles[0].id, 1.0 + i});
      doc.measurements.append({ids.next(), sample, i,
                               QByteArray::number(i)});
    }
    SaveResult first;
    QVERIFY2(repo.save({}, doc, first, &error), qPrintable(error));
    const auto &base = first.document;
    auto next = base;
    if (moveNewSample) {
      TemporaryIdAllocator fresh(next);
      next.sampleTypes.append({fresh.next(), SampType::Plasma});
      next.sampleTypes.move(2, 0);
      next.measurements.append({fresh.next(), next.sampleTypes[0].id, 2, "new"});
    } else {
      next.sampleTypes.move(1, 0);
    }
    QSqlQuery injection(qx::QxSqlDatabase::getDatabase());
    if (injectedFailure)
      QVERIFY(injection.exec(
          "CREATE TRIGGER reject_sample_move BEFORE UPDATE OF samp_type_id ON "
          "d_raw_data BEGIN SELECT RAISE(ABORT,'sample move failed'); END"));
    SaveResult output;
    const bool saved = repo.save(base, next, output, &error);
    QCOMPARE(saved, !injectedFailure);
    ItemPo loaded;
    QVERIFY2(repo.load(base.id, loaded, &error), qPrintable(error));
    if (injectedFailure) {
      QVERIFY(loaded == base);
    } else {
      QVERIFY(loaded == output.document);
      QCOMPARE(loaded.sampleTypes.size(), next.sampleTypes.size());
      for (int i = 0; i < next.sampleTypes.size(); ++i)
        QCOMPARE(loaded.sampleTypes[i].sampleType, next.sampleTypes[i].sampleType);
      QCOMPARE(loaded.subItems[0].id, base.subItems[0].id);
      QCOMPARE(loaded.curves[0].id, base.curves[0].id);
      QCOMPARE(loaded.rangeProfiles[0].id, base.rangeProfiles[0].id);
      for (int i = 0; i < base.sampleTypes.size(); ++i) {
        const auto &oldSample = base.sampleTypes[i];
        const auto found = std::find_if(loaded.sampleTypes.cbegin(),
            loaded.sampleTypes.cend(), [&](const SampTypePo &sample) {
              return sample.sampleType == oldSample.sampleType;
            });
        QVERIFY(found != loaded.sampleTypes.cend());
        QVERIFY(found->id != oldSample.id);
        QCOMPARE(loaded.bindings[i].id, base.bindings[i].id);
        QCOMPARE(loaded.bindings[i].sampleTypeId, found->id);
        QCOMPARE(loaded.bindings[i].curveId, base.curves[0].id);
        QCOMPARE(loaded.bindings[i].rangeProfileId, base.rangeProfiles[0].id);
        QCOMPARE(loaded.bindings[i].subItemId, base.subItems[0].id);
        QCOMPARE(loaded.bindings[i].calibrationFactor, 1.0 + i);
        QCOMPARE(loaded.measurements[i].id, base.measurements[i].id);
        QCOMPARE(loaded.measurements[i].sampleTypeId, found->id);
      }
      if (moveNewSample) {
        QCOMPARE(output.assignedIds.value(next.sampleTypes[0].id),
                 loaded.sampleTypes[0].id);
        QCOMPARE(loaded.measurements.last().sampleTypeId, loaded.sampleTypes[0].id);
      }
      SaveResult unchanged;
      QVERIFY2(repo.save(loaded, loaded, unchanged, &error), qPrintable(error));
      QVERIFY(unchanged.document == loaded);
      QVERIFY(unchanged.assignedIds.isEmpty());
    }
    for (int i = 0; i < base.measurements.size(); ++i) {
      QByteArray wave;
      QVERIFY(repo.readWaveform(base.measurements[i].id, wave, &error));
      QCOMPARE(wave, QByteArray::number(i));
    }
  }
  void rejectedReorderingAndAcceptedAppendRoundTrip() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(
        DatabaseInitializer::createTables(dir.filePath("ordering.db"), &error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    doc.subItems.append({-90, "First"});
    doc.subItems.append({-80, "Second"});
    SaveResult first;
    QVERIFY(repo.save({}, doc, first, &error));
    QCOMPARE(first.document.subItems[1].name, QString("First"));
    QCOMPARE(first.document.subItems[2].name, QString("Second"));
    ItemPo loaded;
    QVERIFY(repo.load(first.document.id, loaded, &error));
    QVERIFY(loaded == first.document);
    auto reordered = loaded;
    std::swap(reordered.subItems[0], reordered.subItems[1]);
    SaveResult output;
    QVERIFY(!repo.save(loaded, reordered, output, &error));
    auto appended = loaded;
    appended.subItems.append({-60, "Appended"});
    QVERIFY(repo.save(loaded, appended, output, &error));
    QVERIFY(repo.load(output.document.id, loaded, &error));
    QVERIFY(loaded == output.document);
  }
  void invalidCoefficientMetadataNeverReplacesSavedDocument() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("coefficients.db"),
                                              &error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    TemporaryIdAllocator ids(doc);
    FittingPo curve;
    curve.id = ids.next();
    curve.name = "linear";
    calibfit::Coefficients c = {};
    c.scalar_count = 2;
    c.scalars[0] = 2;
    c.scalars[1] = 3;
    curve.coefficients = c;
    doc.curves << curve;
    SaveResult first;
    QVERIFY(repo.save({}, doc, first, &error));
    auto working = first.document;
    working.name = "changed";
    working.curves[0].coefficients->degree = 255;
    SaveResult output;
    output.document.id = 999;
    QVERIFY(!repo.save(first.document, working, output, &error));
    QCOMPARE(output.document.id, EntityId(999));
    ItemPo loaded;
    QVERIFY(repo.load(first.document.id, loaded, &error));
    QVERIFY(loaded == first.document);
  }
  void sharedScanSurvivesSubItemDeletionButNotSampleDeletion() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("shared-scan.db"),
                                              &error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    TemporaryIdAllocator ids(doc);
    doc.subItems.append({ids.next(), "Second"});
    doc.measurements.append(
        {ids.next(), doc.sampleTypes[0].id, 0, "shared-wave"});
    SaveResult first;
    QVERIFY(repo.save({}, doc, first, &error));
    auto next = first.document;
    next.subItems.removeFirst();
    SaveResult second;
    QVERIFY2(repo.save(first.document, next, second, &error),
             qPrintable(error));
    QByteArray wave;
    QVERIFY(
        repo.readWaveform(second.document.measurements[0].id, wave, &error));
    QCOMPARE(wave, QByteArray("shared-wave"));
    next = second.document;
    next.sampleTypes.clear();
    next.measurements.clear();
    SaveResult third;
    QVERIFY(repo.save(second.document, next, third, &error));
    QVERIFY(
        !repo.readWaveform(second.document.measurements[0].id, wave, &error));
  }
  void measurementCanMoveBeforeDeletingOldSample_data() {
    QTest::addColumn<bool>("newSample");
    QTest::addColumn<bool>("injectedFailure");
    QTest::newRow("existing-sample") << false << false;
    QTest::newRow("new-sample") << true << false;
    QTest::newRow("existing-sample-rollback") << false << true;
    QTest::newRow("new-sample-rollback") << true << true;
  }
  void measurementCanMoveBeforeDeletingOldSample() {
    QFETCH(bool, newSample);
    QFETCH(bool, injectedFailure);
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("move-wave.db"),
                                              &error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    TemporaryIdAllocator ids(doc);
    doc.sampleTypes.append({ids.next(), SampType::Serum});
    doc.measurements = {{ids.next(), doc.sampleTypes[0].id, 0, "moved wave"},
                        {ids.next(), doc.sampleTypes[0].id, 1, "deleted wave"},
                        {ids.next(), doc.sampleTypes[1].id, 0, "other wave"}};
    SaveResult first;
    QVERIFY2(repo.save({}, doc, first, &error), qPrintable(error));
    const auto &base = first.document;
    auto next = base;
    EntityId targetSample = next.sampleTypes[1].id;
    if (newSample) {
      targetSample = TemporaryIdAllocator(next).next();
      next.sampleTypes.append({targetSample, SampType::Plasma});
    }
    next.measurements[0].sampleTypeId = targetSample;
    next.measurements[0].solutionIndex = 7;
    next.measurements.removeAt(1);
    next.sampleTypes.removeFirst();
    QSqlQuery injection(qx::QxSqlDatabase::getDatabase());
    if (injectedFailure)
      QVERIFY(injection.exec(
          "CREATE TRIGGER reject_wave_move BEFORE UPDATE OF samp_type_id ON "
          "d_raw_data WHEN NEW.id=" +
          QString::number(base.measurements[0].id) +
          " BEGIN SELECT RAISE(ABORT,'wave move failed'); END"));
    SaveResult output;
    output.document.id = 999;
    output.assignedIds.insert(-999, 999);
    const auto unchanged = next;
    const bool saved = repo.save(base, next, output, &error);
    QCOMPARE(saved, !injectedFailure);
    QVERIFY(next == unchanged);
    ItemPo loaded;
    if (injectedFailure) {
      QVERIFY2(error.contains("wave move failed"), qPrintable(error));
      QCOMPARE(output.document.id, EntityId(999));
      QCOMPARE(output.assignedIds.value(-999), EntityId(999));
      QCOMPARE(output.assignedIds.size(), 1);
      QVERIFY2(repo.load(base.id, loaded, &error), qPrintable(error));
      QVERIFY(loaded == base);
    } else {
      QVERIFY2(repo.load(base.id, loaded, &error), qPrintable(error));
      QVERIFY(loaded == output.document);
      QCOMPARE(loaded.measurements.size(), 2);
      QCOMPARE(loaded.measurements[0].id, base.measurements[0].id);
      QCOMPARE(loaded.measurements[0].solutionIndex, 7);
      QVERIFY(!findEntityById(loaded.sampleTypes, base.sampleTypes[0].id));
      const auto expectedSample =
          newSample ? loaded.sampleTypes.last().id : base.sampleTypes[1].id;
      QVERIFY(expectedSample > 0);
      QCOMPARE(loaded.measurements[0].sampleTypeId, expectedSample);
      if (newSample)
        QCOMPARE(output.assignedIds.value(targetSample), expectedSample);
    }
    const QByteArray expectedWaves[] = {"moved wave", "deleted wave",
                                        "other wave"};
    for (int i = 0; i < 3; ++i) {
      QByteArray wave;
      const bool retained = injectedFailure || i != 1;
      QCOMPARE(repo.readWaveform(base.measurements[i].id, wave, &error),
               retained);
      if (retained)
        QCOMPARE(wave, expectedWaves[i]);
    }
  }
  void emptyIdentityFieldsStillParticipateInDuplicateChecks() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("null-identity.db"),
                                              &error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    SaveResult first;
    QVERIFY(repo.save({}, doc, first, &error));
    SaveResult second;
    QVERIFY(!repo.save({}, doc, second, &error));
    QCOMPARE(repo.count(), qint64(1));
  }
  void bindingReferencesCanChangeBeforeDeletingOldParents_data() {
    QTest::addColumn<int>("parents");
    QTest::addColumn<int>("replacement");
    const char *parentNames[] = {"curve", "profile", "both"};
    const char *replacementNames[] = {"clear-reference", "existing-parent",
                                      "new-parent", "clear-binding"};
    for (int parents = 1; parents <= 3; ++parents)
      for (int replacement = 0; replacement < 4; ++replacement)
        QTest::newRow(qPrintable(QString::fromLatin1(parentNames[parents - 1]) +
                                 '-' + replacementNames[replacement]))
            << parents << replacement;
  }
  void bindingReferencesCanChangeBeforeDeletingOldParents() {
    QFETCH(int, parents);
    QFETCH(int, replacement);
    QTemporaryDir dir;
    QString error;
    QVERIFY(
        DatabaseInitializer::createTables(dir.filePath("rebind.db"), &error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    TemporaryIdAllocator ids(doc);
    doc.subItems.append({ids.next(), "Second"});
    FittingPo curve;
    curve.id = ids.next();
    curve.name = "Old curve";
    curve.points = {{1, 2}, {2, 4}};
    doc.curves.append(curve);
    curve.id = ids.next();
    curve.name = "Other curve";
    curve.points = {{10, 20}};
    doc.curves.append(curve);
    RangeProfilePo profile;
    profile.id = ids.next();
    profile.name = "Other profile";
    profile.ranges = {{0, 100, {}, true}};
    doc.rangeProfiles.append(profile);
    doc.bindings = {{doc.subItems[0].id, doc.sampleTypes[0].id,
                     doc.curves[0].id, doc.rangeProfiles[0].id},
                    {doc.subItems[1].id, doc.sampleTypes[0].id,
                     doc.curves[1].id, doc.rangeProfiles[1].id}};
    doc.measurements.append(
        {ids.next(), doc.sampleTypes[0].id, 0, "shared wave"});
    SaveResult first;
    QVERIFY2(repo.save({}, doc, first, &error), qPrintable(error));
    const auto &base = first.document;
    const auto bindingId = base.bindings[0].id;
    const auto otherBinding = base.bindings[1];
    const auto oldCurveId = base.curves[0].id;
    const auto oldProfileId = base.rangeProfiles[0].id;
    auto next = base;
    TemporaryIdAllocator freshIds(next);
    EntityId curveId = 0, profileId = 0;
    if (replacement == 1) {
      curveId = next.curves[1].id;
      profileId = next.rangeProfiles[1].id;
    } else if (replacement == 2) {
      if (parents & 1) {
        curve.id = freshIds.next();
        curve.name = "New curve";
        next.curves.append(curve);
        curveId = curve.id;
      }
      if (parents & 2) {
        profile.id = freshIds.next();
        profile.name = "New profile";
        next.rangeProfiles.append(profile);
        profileId = profile.id;
      }
    }
    if (parents & 1) {
      next.bindings[0].curveId = curveId;
      next.curves.removeFirst();
    }
    if (parents & 2) {
      next.bindings[0].rangeProfileId = profileId;
      next.rangeProfiles.removeFirst();
    }
    if (replacement == 3) {
      next.bindings[0].curveId = 0;
      next.bindings[0].rangeProfileId = 0;
    }
    const bool bindingRemoved = next.bindings[0].empty();
    SaveResult saved;
    QVERIFY2(repo.save(base, next, saved, &error), qPrintable(error));
    ItemPo loaded;
    QVERIFY2(repo.load(base.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == saved.document);
    QCOMPARE(loaded.bindings.size(), bindingRemoved ? 1 : 2);
    const auto *binding = findEntityById(loaded.bindings, bindingId);
    if (bindingRemoved) {
      QVERIFY(!binding);
    } else {
      QVERIFY(binding);
      EntityId expectedCurve = parents & 1 ? curveId : oldCurveId;
      EntityId expectedProfile = parents & 2 ? profileId : oldProfileId;
      if (replacement == 2) {
        if (parents & 1) {
          expectedCurve = loaded.curves.last().id;
          QVERIFY(expectedCurve > 0);
          QCOMPARE(saved.assignedIds.value(curveId), expectedCurve);
        }
        if (parents & 2) {
          expectedProfile = loaded.rangeProfiles.last().id;
          QVERIFY(expectedProfile > 0);
          QCOMPARE(saved.assignedIds.value(profileId), expectedProfile);
        }
      }
      QCOMPARE(binding->curveId, expectedCurve);
      QCOMPARE(binding->rangeProfileId, expectedProfile);
    }
    const auto *unchanged = findEntityById(loaded.bindings, otherBinding.id);
    QVERIFY(unchanged);
    QVERIFY(*unchanged == otherBinding);
    QByteArray wave;
    QVERIFY(repo.readWaveform(loaded.measurements[0].id, wave, &error));
    QCOMPARE(wave, QByteArray("shared wave"));
    QSqlQuery query(qx::QxSqlDatabase::getDatabase());
    for (const auto &entry :
         {qMakePair(QString("d_fitt_point WHERE fitting_id="),
                    parents & 1 ? oldCurveId : EntityId(0)),
          qMakePair(QString("t_range WHERE range_profile_id="),
                    parents & 2 ? oldProfileId : EntityId(0))}) {
      if (!entry.second)
        continue;
      QVERIFY(query.exec("SELECT COUNT(*) FROM " + entry.first +
                         QString::number(entry.second)));
      QVERIFY(query.next());
      QCOMPARE(query.value(0).toInt(), 0);
    }
  }
  void failedSaveRollsBackEarlierWritesAndDoesNotPublishIds() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(
        DatabaseInitializer::createTables(dir.filePath("rollback.db"), &error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    doc.name = "Before";
    doc.code = "R";
    doc.batchNumber = "B";
    TemporaryIdAllocator ids(doc);
    FittingPo curve;
    curve.id = ids.next();
    curve.name = "A";
    curve.points = {{1, 2}, {2, 4}};
    doc.curves << curve;
    doc.bindings.append({doc.subItems[0].id, doc.sampleTypes[0].id, curve.id,
                         doc.rangeProfiles[0].id});
    SaveResult first;
    QVERIFY2(repo.save({}, doc, first, &error), qPrintable(error));
    ItemPo base;
    QVERIFY(repo.load(first.document.id, base, &error));
    auto next = base;
    next.name = "After";
    next.curves[0].points.resize(1);
    TemporaryIdAllocator add(next);
    FittingPo fresh;
    fresh.id = add.next();
    fresh.name = "New";
    next.curves << fresh;
    next.subItems.append({add.next(), "New project"});
    next.bindings.append({next.subItems.last().id, next.sampleTypes[0].id,
                          fresh.id, next.rangeProfiles[0].id});
    const auto unchanged = next;
    QSqlQuery injection(qx::QxSqlDatabase::getDatabase());
    QVERIFY(
        injection.exec("CREATE TRIGGER inject_failure BEFORE INSERT ON "
                       "d_binding BEGIN SELECT RAISE(ABORT,'injected'); END"));
    SaveResult output;
    output.document.id = 999;
    QVERIFY(!repo.save(base, next, output, &error));
    QVERIFY(error.contains("injected"));
    QCOMPARE(output.document.id, EntityId(999));
    QVERIFY(next == unchanged);
    QVERIFY(injection.exec("DROP TRIGGER inject_failure"));
    ItemPo loaded;
    QVERIFY(repo.load(base.id, loaded, &error));
    QVERIFY(loaded == base);
  }
  void mismatchedSchemaIsRejectedWithoutChangingIt() {
    QTemporaryDir dir;
    QString error;
    auto file = dir.filePath("schema.db");
    QVERIFY(DatabaseInitializer::createTables(file, &error));
    QSqlQuery query(qx::QxSqlDatabase::getDatabase());
    QVERIFY(query.exec("ALTER TABLE t_item ADD obsolete INTEGER"));
    QVERIFY(!DatabaseInitializer::createTables(file, &error));
    QVERIFY(error.contains("t_item"));
    QVERIFY(query.exec("SELECT obsolete FROM t_item"));
  }
  void freshSchemaDefaultsBindingFactor() {
    QTemporaryDir dir;
    QString error;
    QVERIFY2(
        DatabaseInitializer::createTables(dir.filePath("factor.db"), &error),
        qPrintable(error));
    QSqlQuery query(qx::QxSqlDatabase::getDatabase());
    QVERIFY(query.exec("INSERT INTO d_binding (item_id) VALUES (1)"));
    QVERIFY2(query.exec("SELECT calibration_factor FROM d_binding"),
             qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toDouble(), 1.0);
  }
  void factorOnlyDraftRoundTripsAndUpdates() {
    QTemporaryDir dir;
    QString error;
    QVERIFY2(
        DatabaseInitializer::createTables(dir.filePath("draft.db"), &error),
        qPrintable(error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    doc.bindings.append(
        {doc.subItems[0].id, doc.sampleTypes[0].id, 0, 0, 1.25});
    SaveResult inserted;
    QVERIFY2(repo.save({}, doc, inserted, &error), qPrintable(error));
    ItemPo loaded;
    QVERIFY2(repo.load(inserted.document.id, loaded, &error),
             qPrintable(error));
    QCOMPARE(loaded.bindings.size(), 1);
    QCOMPARE(loaded.bindings[0].calibrationFactor, 1.25);
    const auto bindingId = loaded.bindings[0].id;

    auto updated = loaded;
    updated.bindings[0].calibrationFactor = 1.75;
    SaveResult saved;
    QVERIFY2(repo.save(loaded, updated, saved, &error), qPrintable(error));
    QVERIFY2(repo.load(saved.document.id, loaded, &error), qPrintable(error));
    QCOMPARE(loaded.bindings.size(), 1);
    QCOMPARE(loaded.bindings[0].id, bindingId);
    QCOMPARE(loaded.bindings[0].calibrationFactor, 1.75);
  }
  void nullableCalibrationPointsRoundTripWithoutChangingSchema() {
    QTemporaryDir dir;
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(dir.filePath("nullable.db"), &error),
             qPrintable(error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    doc.name = doc.code = "Nullable";
    TemporaryIdAllocator ids(doc);
    FittingPo curve;
    curve.id = ids.next();
    curve.name = "Draft";
    curve.points.resize(4);
    curve.points[0].concentration = 0.0;
    curve.points[2].response = 0.0;
    curve.points[3] = FittPointPo(10, 20);
    doc.curves.append(curve);
    SaveResult saved;
    QVERIFY2(repo.save({}, doc, saved, &error), qPrintable(error));
    QSqlQuery sql(qx::QxSqlDatabase::getDatabase());
    QVERIFY(sql.exec("SELECT solubility, reactivity FROM d_fitt_point ORDER BY id"));
    QVERIFY(sql.next());
    QVERIFY(!sql.isNull(0) && sql.isNull(1));
    QCOMPARE(sql.value(0).toDouble(), 0.0);
    QVERIFY(sql.next());
    QVERIFY(sql.isNull(0) && sql.isNull(1));
    QVERIFY(sql.next());
    QVERIFY(sql.isNull(0) && !sql.isNull(1));
    QCOMPARE(sql.value(1).toDouble(), 0.0);
    sql.finish();
    ItemPo loaded;
    QVERIFY2(repo.load(saved.document.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded.curves[0].points == curve.points);
    auto next = loaded;
    next.curves[0].points[0].response = 7.0;
    next.curves[0].points[3].concentration = QVariant();
    SaveResult updated;
    QVERIFY2(repo.save(loaded, next, updated, &error), qPrintable(error));
    QVERIFY2(repo.load(updated.document.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded.curves[0].points == next.curves[0].points);
    QCOMPARE(loaded.curves[0].points[0].id, saved.document.curves[0].points[0].id);
    const auto project = dir.filePath("nullable.fprj");
    QVERIFY2(repo.exportProject(loaded.id, project, &error), qPrintable(error));
    ItemPo imported;
    QVERIFY2(ItemRepository::importProject(project, imported, &error), qPrintable(error));
    QVERIFY(imported.curves[0].points == next.curves[0].points);
  }
  void savesIdsPointsAndWaveformsAtomically() {
    QTemporaryDir dir;
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(dir.filePath("test.db"), &error),
             qPrintable(error));
    ItemRepository repo;
    auto doc = makeDefaultItemPo();
    doc.name = "Test";
    doc.code = "T";
    doc.batchNumber = "B";
    TemporaryIdAllocator ids(doc);
    FittingPo curve;
    curve.id = ids.next();
    curve.name = "A";
    curve.points = {{1, 2}, {2, 4}, {3, 6}, {4, 8}, {5, 10}};
    doc.curves << curve;
    RawDataPo record;
    record.id = ids.next();
    record.sampleTypeId = doc.sampleTypes[0].id;
    record.newPayload = "wave";
    doc.measurements << record;
    SaveResult saved;
    QVERIFY2(repo.save({}, doc, saved, &error), qPrintable(error));
    QVERIFY(saved.document.id > 0);
    QVERIFY(saved.document.curves[0].id > 0);
    ItemPo loaded;
    QVERIFY2(repo.load(saved.document.id, loaded, &error), qPrintable(error));
    QCOMPARE(loaded.curves[0].points, doc.curves[0].points);
    QByteArray payload;
    QVERIFY(repo.readWaveform(loaded.measurements[0].id, payload, &error));
    QCOMPARE(payload, QByteArray("wave"));
    auto changed = loaded;
    changed.curves[0].points.resize(2);
    TemporaryIdAllocator add(changed);
    FittingPo other;
    other.id = add.next();
    other.name = "B";
    changed.curves << other;
    SaveResult saved2;
    QVERIFY2(repo.save(loaded, changed, saved2, &error), qPrintable(error));
    auto before = saved2.document;
    auto next = before;
    next.curves.removeLast();
    next.curves[0].points = {{1, 2}, {2, 4}, {3, 6}, {4, 8}, {5, 10}};
    SaveResult saved3;
    QVERIFY2(repo.save(before, next, saved3, &error), qPrintable(error));
    QVERIFY(repo.load(saved3.document.id, loaded, &error));
    QCOMPARE(loaded.curves[0].points, next.curves[0].points);
    QVERIFY(repo.readWaveform(loaded.measurements[0].id, payload, &error));
    QCOMPARE(payload, QByteArray("wave"));
    QVERIFY(repo.remove(loaded.id, &error));
    QCOMPARE(repo.count(), qint64(0));
  }
};
QTEST_GUILESS_MAIN(ItemRepositoryTest)
#include "ItemRepositoryTest.moc"
