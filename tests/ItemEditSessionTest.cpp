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
