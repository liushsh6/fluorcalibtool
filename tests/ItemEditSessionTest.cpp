#include "middle/service/ItemEditSession.h"
#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include <QTemporaryDir>
#include <QtTest>
#include <QxOrm.h>
class ItemEditSessionTest : public QObject {
  Q_OBJECT
private slots:
  void init() { qx::QxSqlDatabase::clearAllDatabases(); }
  void signalChangesInvalidateCalibrationButHiddenBackgroundDoesNot() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(DatabaseInitializer::createTables(dir.filePath("invalidation.db"), &error));
    auto item=makeDefaultItemPo();
    FittingPo curve;
    curve.id=-100; curve.name="fitted";
    curve.coefficients=calibfit::Coefficients{};
    curve.coefficients->scalar_count=2;
    curve.coefficients->scalars[0]=1;
    curve.coefficients->scalars[1]=0;
    curve.points={{1,10},{2,20}};
    item.curves.append(curve);
    ItemRepository repo;
    ItemEditSession session(repo);
    QVERIFY2(session.create(item,&error),qPrintable(error));
    auto next=session.current(); next.isRemoveBase=!next.isRemoveBase;
    QVERIFY(session.replaceWorking(next,&error));
    QVERIFY(session.current().curves[0].coefficients.has_value());
    next=session.current(); next.peakAlgor=0;
    QVERIFY2(session.replaceWorking(next,&error),qPrintable(error));
    QVERIFY(!session.current().curves[0].coefficients.has_value());
    QVERIFY(session.current().curves[0].points == curve.points);
    QVERIFY(session.current().curves[0].coefficientBlob.isEmpty());
  }
  void createRejectsDirtyWithoutNotifications() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(
        DatabaseInitializer::createTables(dir.filePath("create.db"), &error));
    ItemRepository repo;
    ItemEditSession session(repo);
    QSignalSpy changed(&session, &ItemEditSession::itemChanged);
    QSignalSpy dirty(&session, &ItemEditSession::dirtyChanged);
    QVERIFY(session.create(makeDefaultItemPo(), &error));
    QVERIFY(error.isEmpty());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(dirty.count(), 1);
    auto edited = session.current();
    edited.name = "UNSAVED";
    QVERIFY(session.replaceWorking(edited, &error));
    changed.clear();
    dirty.clear();
    QVERIFY(!session.create(makeDefaultItemPo(), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(session.current() == edited);
    QVERIFY(session.isDirty());
    QCOMPARE(changed.count(), 0);
    QCOMPARE(dirty.count(), 0);
  }
  void snapshotsNotificationsAndRejectedEdits() {
    QTemporaryDir dir;
    QString error;
    QVERIFY(
        DatabaseInitializer::createTables(dir.filePath("session.db"), &error));
    ItemRepository repo;
    ItemEditSession session(repo);
    session.create(makeDefaultItemPo());
    QVERIFY(session.isDirty());
    QVERIFY(session.commit(&error));
    QVERIFY(!session.isDirty());
    const auto original = session.current();
    QSignalSpy changed(&session, &ItemEditSession::itemChanged);
    QSignalSpy dirty(&session, &ItemEditSession::dirtyChanged);
    auto next = original;
    next.name = "Edited";
    QVERIFY(session.replaceWorking(next, &error));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(dirty.count(), 1);
    QVERIFY(session.isDirty());
    auto invalid = next;
    invalid.peaks[0].startPos = -1;
    QVERIFY(!session.replaceWorking(invalid, &error));
    QVERIFY(session.current() == next);
    QCOMPARE(changed.count(), 1);
    session.discard();
    QVERIFY(session.current() == original);
    QVERIFY(!session.isDirty());
    auto edited = original;
    edited.name = "Again";
    QVERIFY(session.replaceWorking(edited, &error));
    QSqlQuery query(qx::QxSqlDatabase::getDatabase());
    QVERIFY(query.exec("DROP TABLE d_peak"));
    QVERIFY(!session.commit(&error));
    QVERIFY(session.current() == edited);
    QVERIFY(session.isDirty());
  }
};
QTEST_GUILESS_MAIN(ItemEditSessionTest)
#include "ItemEditSessionTest.moc"
