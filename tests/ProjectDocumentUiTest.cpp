#include "edition.hpp"
#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include "middle/model/ItemModel.h"
#include "middle/service/ItemEditSession.h"
#include "public/network/DeviceServer.h"
#include "settings/AppPaths.h"
#include "settings/DbgCfg.h"
#include "settings/LogCfg.h"
#include "settings/SysCfg.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/page/HomePageWgt.h"
#include "widgets/page/ItemPageWgt.h"
#include "widgets/page/MeasPageWgt.h"
#include "widgets/widget/MainWindow.h"
#include <QAbstractButton>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QtEndian>
#include <QtTest>
#include <memory>

class ProjectDocumentUiTest : public QObject {
  Q_OBJECT
  QTemporaryDir databaseDirectory;
  int serial = 0;
  EntityId savedFixture(bool fitted = false) {
    auto &session = ItemEditSession::instance();
    session.clear();
    auto document = makeDefaultItemPo();
    document.name = document.code = QString("item%1").arg(++serial);
    document.batchNumber = "batch";
    if (fitted) {
      TemporaryIdAllocator ids(document);
      FittingPo curve;
      curve.id = ids.next();
      curve.name = QStringLiteral("Fitted");
      curve.points = {{1, 10}, {2, 20}};
      curve.coefficients.emplace();
      curve.coefficients->scalar_count = 2;
      curve.coefficients->scalars[0] = 1;
      document.curves.append(curve);
    }
    SaveResult result;
    QString error;
    if (!ItemRepository::instance().save({}, document, result, &error)) {
      QTest::qFail(qPrintable(error), __FILE__, __LINE__);
      return 0;
    }
    if (!session.open(result.document.id, &error)) {
      QTest::qFail(qPrintable(error), __FILE__, __LINE__);
      return 0;
    }
    return result.document.id;
  }
  static void navigate(MainWindow &window, EPageModel page) {
    QVERIFY(QMetaObject::invokeMethod(&window, "switchPage",
                                      Q_ARG(int, int(page))));
  }
  std::unique_ptr<QTimer>
  answerPrompts(QVector<QMessageBox::StandardButton> answers,
                QStringList &observed) {
    auto timer = std::make_unique<QTimer>();
    connect(timer.get(), &QTimer::timeout, this,
            [answers, &observed]() mutable {
              if (answers.isEmpty())
                return;
              for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *message = qobject_cast<QMessageBox *>(widget);
                if (!message || !message->isVisible())
                  continue;
                observed.append(message->text());
                const auto choice = answers.takeFirst();
                if (auto *button = message->button(choice))
                  button->click();
                else
                  message->reject();
                return;
              }
            });
    timer->start(1);
    return timer;
  }

private slots:
  void initTestCase() {
    qRegisterMetaType<EntityId>("EntityId");
    cfg::App::instance().setFileName(databaseDirectory.filePath("test.ini"));
    cfg::App::instance().createSettings<DbgCfg>("debug");
    cfg::App::instance().createSettings<LogCfg>("log");
    cfg::App::instance().createSettings<SysCfg>("sys");
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(
                 databaseDirectory.filePath("database_v2.db"), &error),
             qPrintable(error));
  }
  void init() {
    DeviceServer::instance().stop();
    QVERIFY(ItemEditSession::instance().create(makeDefaultItemPo()));
  }
  void cleanup() {
    DeviceServer::instance().stop();
    ItemEditSession::instance().clear();
  }
  void homeProjectActionsFollowSelectionAndRequestSharedWorkflows() {
    const auto id = savedFixture();
    QVERIFY(id);
    HomePageWgt page;
    auto *add = page.findChild<QPushButton *>("btnAdd");
    auto *remove = page.findChild<QPushButton *>("btnDel");
    auto *import = page.findChild<QPushButton *>("btnImportProject");
    auto *exportButton = page.findChild<QPushButton *>("btnExportProject");
    QVERIFY(add && remove && import && exportButton);
    QVERIFY(!page.findChild<QPushButton *>("btnLoadQRcode"));
    QVERIFY(!page.findChild<QPushButton *>("btnImportReagent"));
    QVERIFY(!exportButton->isEnabled());
    QVERIFY(!remove->isEnabled());
    if (FLUORCALIBTOOL_LITE) {
      QVERIFY(add->isHidden() && import->isHidden() && exportButton->isHidden());
      auto *qr = page.findChild<QPushButton *>("btnImportQr");
      QVERIFY(qr && !qr->isHidden());
      QSignalSpy qrRequested(&page, &HomePageWgt::importQrRequested);
      qr->click();
      QCOMPARE(qrRequested.count(), 1);
      QVERIFY(page.selectItem(id));
      QVERIFY(remove->isEnabled());
      QVERIFY(!exportButton->isEnabled());
      auto *table = page.findChild<QTableView *>("tableView");
      QVERIFY(table->isColumnHidden(3) && table->isColumnHidden(5));
      table->clearSelection();
      QVERIFY(!remove->isEnabled());
      return;
    }
    QVERIFY(!page.findChild<QPushButton *>("btnImportQr"));
    QVERIFY(import->isEnabled());
    QSignalSpy importRequested(&page, &HomePageWgt::importProjectRequested);
    QSignalSpy exportRequested(&page, &HomePageWgt::exportProjectRequested);
    import->click();
    QCOMPARE(importRequested.count(), 1);
    QVERIFY(page.selectItem(id));
    QVERIFY(remove->isEnabled());
    QVERIFY(exportButton->isEnabled());
    exportButton->click();
    QCOMPARE(exportRequested.count(), 1);
    page.findChild<QTableView *>("tableView")->clearSelection();
    QVERIFY(!exportButton->isEnabled());
    QVERIFY(!remove->isEnabled());
  }
  void peakDragPublishesAtomicDocument() {
    ItemPageWgt page;
    page.onEnter(EHome);
    auto &session = ItemEditSession::instance();
    QSignalSpy changed(&session, &ItemEditSession::itemChanged);
    QVERIFY(page.setPeakRange(0, 20, 90));
    QCOMPARE(session.current().peaks[0].startPos, 20);
    QCOMPARE(session.current().peaks[0].endPos, 90);
    QCOMPARE(changed.count(), 1);
    const auto before = session.current();
    QVERIFY(!page.setPeakRange(0, 90, 20));
    QVERIFY(session.current() == before);
    QCOMPARE(changed.count(), 1);
    auto *table = page.findChild<QTableView *>("tableView");
    QVERIFY(table);
    QCOMPARE(table->model()->index(0, 0).data().toInt(), 20);
  }
  void peakTableValidatesOnlyOnSave() {
    QVERIFY(savedFixture());
    ItemPageWgt page;
    page.onEnter(EHome);
    auto *table = page.findChild<QTableView *>("tableView");
    QVERIFY(table);
    auto &session = ItemEditSession::instance();
    const auto before = session.current();
    QSignalSpy changed(&session, &ItemEditSession::itemChanged);
    QVERIFY(table->model()->setData(table->model()->index(0, 0), 510));
    QCOMPARE(table->model()->index(0, 0).data().toInt(), 510);
    QVERIFY(session.current() == before);
    QVERIFY(page.isChangeData());
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Cancel}, observed);
      QVERIFY(!page.save());
    }
    QCOMPARE(observed.size(), 1);
    QCOMPARE(table->model()->index(0, 0).data().toInt(), 510);
    QVERIFY(session.current() == before);
    QVERIFY(table->model()->setData(table->model()->index(0, 1), 590));
    QVERIFY(session.current() == before);
    QCOMPARE(changed.count(), 0);
    QVERIFY(page.save());
    QCOMPARE(session.current().peaks[0].startPos, 510);
    QCOMPARE(session.current().peaks[0].endPos, 590);
    QVERIFY(!session.isDirty());
    QVERIFY(!page.isChangeData());

    QVERIFY(table->model()->setData(table->model()->index(0, 1), 100));
    QCOMPARE(table->model()->index(0, 1).data().toInt(), 100);
    QVERIFY(table->model()->setData(table->model()->index(0, 0), 20));
    QCOMPARE(session.current().peaks[0].startPos, 510);
    page.giveUp();
    QCOMPARE(table->model()->index(0, 0).data().toInt(), 510);
    QCOMPARE(table->model()->index(0, 1).data().toInt(), 590);
    QVERIFY(!page.isChangeData());
  }
  void sampleTypeButtonsMoveSelectionAndPersistOrder() {
    QVERIFY(savedFixture());
    auto &session = ItemEditSession::instance();
    ItemPageWgt page;
    page.onEnter(EHome);
    auto *samples = page.findChild<QListView *>("listViewSamp");
    auto *up = page.findChild<QToolButton *>("btnMoveStUp");
    auto *down = page.findChild<QToolButton *>("btnMoveStDown");
    auto *add = page.findChild<QPushButton *>("btnAddSt");
    QVERIFY(samples && up && down && add);
    QVERIFY(!up->isEnabled() && !down->isEnabled());
    add->click();
    QCOMPARE(samples->currentIndex().row(), 1);
    QVERIFY(up->isEnabled() && !down->isEnabled());
    const auto before = session.current().sampleTypes;
    up->click();
    QCOMPARE(samples->currentIndex().row(), 0);
    QCOMPARE(session.current().sampleTypes[0].id, before[1].id);
    QCOMPARE(session.current().sampleTypes[1].id, before[0].id);
    QVERIFY(!up->isEnabled() && down->isEnabled());
    down->click();
    QCOMPARE(samples->currentIndex().row(), 1);
    QVERIFY(session.current().sampleTypes == before);
    up->click();
    QString error;
    QVERIFY2(session.commit(&error), qPrintable(error));
    QCOMPARE(session.current().sampleTypes[0].sampleType, before[1].sampleType);
    QCOMPARE(session.current().sampleTypes[1].sampleType, before[0].sampleType);
    const auto id = session.current().id;
    session.clear();
    QVERIFY2(session.open(id, &error), qPrintable(error));
    QCOMPARE(samples->model()->index(0, 0).data().toInt(), int(before[1].sampleType));
    QCOMPARE(samples->model()->index(1, 0).data().toInt(), int(before[0].sampleType));
  }
  void deletingItemKeepsWaveformsAndSampleDeletionRemovesThem() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    TemporaryIdAllocator ids(doc);
    doc.subItems.append(SubItemPo{ids.next()});
    doc.bindings = {{doc.subItems[0].id,
                     doc.sampleTypes[0].id,
                     {},
                     doc.rangeProfiles[0].id},
                    {doc.subItems[1].id,
                     doc.sampleTypes[0].id,
                     {},
                     doc.rangeProfiles[0].id}};
    doc.measurements = {{ids.next(), doc.sampleTypes[0].id, 0, "wave0"},
                        {ids.next(), doc.sampleTypes[0].id, 0, "wave1"}};
    QVERIFY(session.replaceWorking(doc));
    ItemPageWgt page;
    page.onEnter(EHome);
    auto *count = page.findChild<QComboBox *>("cbbSubItemSize");
    QVERIFY(count);
    count->setCurrentIndex(0);
    QCOMPARE(session.current().subItems.size(), 1);
    QCOMPARE(session.current().bindings.size(), 1);
    QCOMPARE(session.current().measurements.size(), 2);
    QCOMPARE(session.current().measurements[0].newPayload, QByteArray("wave0"));
    QCOMPARE(session.current().measurements[1].newPayload, QByteArray("wave1"));
    count->setCurrentIndex(1);
    QCOMPARE(session.current().subItems.size(), 2);
    QVERIFY(session.current().subItems[1].id != doc.subItems[1].id);
    auto withSample = session.current();
    TemporaryIdAllocator sampleIds(withSample);
    const auto extraSample = sampleIds.next();
    withSample.sampleTypes.append({extraSample, SampType::Serum});
    withSample.measurements.append(
        {sampleIds.next(), extraSample, 0, "sample2"});
    QVERIFY(session.replaceWorking(withSample));
    auto *samples = page.findChild<QListView *>("listViewSamp");
    QVERIFY(samples);
    samples->setCurrentIndex(samples->model()->index(1, 0));
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnDelSt_clicked"));
    QCOMPARE(session.current().sampleTypes.size(), 1);
    QCOMPARE(session.current().measurements.size(), 2);
    QCOMPARE(session.current().measurements[1].newPayload, QByteArray("wave1"));
  }
  void unfinishedTextStaysInLocalEditor() {
    QVERIFY(savedFixture());
    ItemPageWgt page;
    page.onEnter(EHome);
    auto *name = page.findChild<QLineEdit *>("letName");
    QVERIFY(name);
    const auto before = ItemEditSession::instance().current();
    name->clear();
    QMetaObject::invokeMethod(name, "textEdited", Q_ARG(QString, QString()));
    QVERIFY(ItemEditSession::instance().current() == before);
    page.giveUp();
    QVERIFY(ItemEditSession::instance().current() == before);
  }
  void newDialogIsValueOnlyAndCancelDoesNotChangeSession() {
    const auto before = ItemEditSession::instance().current();
    NewItemDlg dialog;
    auto *name = dialog.findChild<QLineEdit *>("letName");
    QVERIFY(name);
    name->setText("Test");
    const auto document = dialog.document(5);
    QCOMPARE(document.subItems.size(), 5);
    QSet<EntityId> ids;
    ids.insert(document.id);
    for (const auto &sub : document.subItems) {
      QVERIFY(!ids.contains(sub.id));
      ids.insert(sub.id);
    }
    for (const auto &sample : document.sampleTypes) {
      QVERIFY(!ids.contains(sample.id));
      ids.insert(sample.id);
    }
    dialog.reject();
    QVERIFY(ItemEditSession::instance().current() == before);
  }
  void noDocumentPageIsSafe() {
    ItemEditSession::instance().clear();
    ItemPageWgt page;
    QVERIFY(!page.isEnabled());
    page.onEnter(EHome);
    QVERIFY(page.onLeave(EHome));
    QVERIFY(!page.setPeakRange(0, 1, 10));
    auto *count = page.findChild<QComboBox *>("cbbSubItemSize");
    QVERIFY(count);
    count->setCurrentIndex(2);
    QVERIFY(!ItemEditSession::instance().hasItem());
  }
  void peakCountAndSamplingChangesKeepDraftValues() {
    QVERIFY(savedFixture());
    ItemPageWgt page;
    page.onEnter(EHome);
    auto &session = ItemEditSession::instance();
    auto *table = page.findChild<QTableView *>("tableView");
    auto *count = page.findChild<QComboBox *>("cbbPeakSize");
    auto *sampling = page.findChild<QSpinBox *>("sbxColle");
    QVERIFY(table);
    QVERIFY(count);
    QVERIFY(sampling);
    const auto before = session.current();
    QVERIFY(table->model()->setData(table->model()->index(0, 0), -1));
    QVERIFY(session.current() == before);
    QCOMPARE(table->model()->index(0, 0).data().toInt(), -1);
    count->setCurrentIndex(4);
    QVERIFY(!table->isRowHidden(5));
    count->setCurrentIndex(0);
    QVERIFY(table->isRowHidden(5));
    count->setCurrentIndex(4);
    QVERIFY(!table->isRowHidden(5));
    QCOMPARE(table->model()->index(0, 0).data().toInt(), -1);
    sampling->setValue(800);
    QVERIFY(session.current() == before);
    auto *name = page.findChild<QLineEdit *>("letName");
    QVERIFY(name);
    QMetaObject::invokeMethod(name, "textEdited", Q_ARG(QString, name->text()));
    QMetaObject::invokeMethod(name, "editingFinished");
    QCOMPARE(table->model()->index(0, 0).data().toInt(), -1);
    QVERIFY(table->model()->setData(table->model()->index(0, 0), 700));
    QVERIFY(table->model()->setData(table->model()->index(0, 1), 790));
    QVERIFY(page.save());
    QCOMPARE(session.current().collectingPoints, 800);
    QCOMPARE(session.current().peaks.size(), 6);
    QCOMPARE(session.current().peaks[0].startPos, 700);
    QCOMPARE(session.current().peaks[0].endPos, 790);
    for (int i = 0; i < 6; ++i)
      QCOMPARE(int(session.current().peaks[i].peakType), i);
  }
  void homeFindsIdentityBeyondFirstPageWithoutOpeningOtherDocuments() {
    auto &repository = ItemRepository::instance();
    EntityId target = 0;
    QString error;
    for (int i = 0; i < 43; ++i) {
      auto document = makeDefaultItemPo();
      document.name = document.code = QString("page%1").arg(i);
      document.batchNumber = "batch";
      SaveResult result;
      QVERIFY2(repository.save({}, document, result, &error),
               qPrintable(error));
      if (i == 0)
        target = result.document.id;
    }
    ItemEditSession::instance().clear();
    HomePageWgt home;
    QSignalSpy changed(&ItemEditSession::instance(),
                       &ItemEditSession::itemChanged);
    home.selectItem(target);
    QVERIFY(ItemEditSession::instance().hasItem());
    QCOMPARE(ItemEditSession::instance().current().id, target);
    QCOMPARE(changed.count(), 1);
    auto *table = home.findChild<QTableView *>("tableView");
    QVERIFY(table);
    auto *model = qobject_cast<ItemModel *>(table->model());
    QVERIFY(model);
    QVERIFY(model->currentPage() > 0);
  }
  void dirtySessionBlocksDebugReagentCreation() {
    auto &session = ItemEditSession::instance();
    QVERIFY(session.isDirty());
    const auto before = session.current();
    DebugPageWgt page;
    page.onEnter(EHome);
    QSignalSpy created(&page, &DebugPageWgt::reagentCreated);
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Ok}, observed);
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnAsNewReagent_clicked"));
    QCOMPARE(observed.size(), FLUORCALIBTOOL_LITE ? 0 : 1);
    QVERIFY(created.isEmpty());
    QVERIFY(session.current() == before);
  }
  void debugValuesCsvAndReagentCreationKeepCurrentSession() {
    QVERIFY(savedFixture());
    DbgCfg config;
    cfg::App::instance().read(config);
    config.m_pointCount = 600;
    config.m_pos1Vect = {0, 150, 300, 450};
    config.m_pos2Vect = {149, 299, 449, 599};
    config.m_numberVect = {20, 20, 20, 20};
    config.m_formulaTypeVect = {0};
    config.m_formulaP1Vect = {0};
    config.m_formulaP2Vect = {1};
    config.m_formulaP3Vect = {2};
    cfg::App::instance().write(config);
    const auto before = ItemEditSession::instance().current();
    DebugPageWgt page;
    page.onEnter(EHome);
    QVERIFY(page.setPeakRange(0, 10, 140));
    QCOMPARE(page.peakRanges()[0].startPos, 10);
    QVERIFY(!page.setPeakRange(0, -1, 140));
    QVERIFY(!page.setPeakRange(0, 140, 130));
    auto *peakTable = page.findChild<QTableView *>("tableViewPeak");
    QVERIFY(peakTable);
    peakTable->model()->setData(peakTable->model()->index(0, 2), -1);
    QCOMPARE(page.peakRanges()[0].number, 20);
    auto *count = page.findChild<QComboBox *>("cbbPeak");
    QVERIFY(count);
    count->setCurrentIndex(4);
    QCOMPARE(page.peakRanges().size(), 6);
    count->setCurrentIndex(2);
    QCOMPARE(page.peakRanges().size(), 4);
    QByteArray waveform(1200, '\0');
    for (int i = 0; i < 600; ++i)
      qToLittleEndian<quint16>(i % 150 == 60 ? 1000 : 20,
                               reinterpret_cast<uchar *>(waveform.data()) +
                                   i * 2);
    QVERIFY(QMetaObject::invokeMethod(
        &page, "onSignalAcqReceivedFromDevice", Q_ARG(QByteArray, waveform),
        Q_ARG(uint32_t, uint32_t(600)), Q_ARG(bool, false),
        Q_ARG(QString, QString("deviceA"))));
    QTemporaryDir directory;
    QString error;
    QVERIFY2(page.exportData(directory.path(), &error), qPrintable(error));
    const auto files = QDir(directory.path()).entryList({"*.csv"}, QDir::Files);
    QCOMPARE(files.size(), 1);
    QFile csv(directory.filePath(files[0]));
    QVERIFY(csv.open(QIODevice::ReadOnly));
    const auto content = QString::fromUtf8(csv.readAll());
    QVERIFY(content.contains(QString::fromUtf8("原始数据")));
    QVERIFY(content.contains("\"1000\""));
    QSignalSpy created(&page, &DebugPageWgt::reagentCreated);
    if (FLUORCALIBTOOL_LITE) {
      QVERIFY(page.findChild<QPushButton *>("btnAsNewReagent")->isHidden());
      QVERIFY(QMetaObject::invokeMethod(&page, "on_btnAsNewReagent_clicked"));
      QVERIFY(created.isEmpty());
      QVERIFY(ItemEditSession::instance().current() == before);
      QVERIFY(page.onLeave(EHome));
      return;
    }
    QTimer::singleShot(0, this, [] {
      for (auto *widget : QApplication::topLevelWidgets()) {
        auto *dialog = qobject_cast<NewItemDlg *>(widget);
        if (!dialog)
          continue;
        dialog->findChild<QLineEdit *>("letName")->setText("DebugNew");
        dialog->findChild<QLineEdit *>("letCode")->setText("DebugNew");
        QMetaObject::invokeMethod(dialog, "on_btnOk_clicked");
        return;
      }
    });
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnAsNewReagent_clicked"));
    QCOMPARE(created.size(), 1);
    ItemPo loaded;
    QVERIFY2(ItemRepository::instance().load(created[0][0].toLongLong(), loaded,
                                             &error),
             qPrintable(error));
    QVERIFY(loaded.peaks == page.peakRanges());
    QCOMPARE(loaded.collectingPoints, 600);
    QCOMPARE(loaded.subItems.size(), 1);
    QCOMPARE(int(loaded.subItems[0].p2), 1);
    QVERIFY(ItemEditSession::instance().current() == before);
    QVERIFY(page.onLeave(EHome));
  }
  void moduleNavigationCancelDiscardAndSave_data() {
    QTest::addColumn<int>("source");
    QTest::addColumn<int>("target");
    if (!FLUORCALIBTOOL_LITE) QTest::newRow("project") << int(EItem) << int(ETest);
    QTest::newRow("measurement") << int(ETest) << int(EFitting);
    QTest::newRow("calibration") << int(EFitting) << int(EGenerate);
    QTest::newRow("generation") << int(EGenerate) << int(FLUORCALIBTOOL_LITE ? ETest : EItem);
  }
  void moduleNavigationCancelDiscardAndSave() {
    QFETCH(int, source);
    QFETCH(int, target);
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    QVERIFY(savedFixture());
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget");
    QVERIFY(stack);
    navigate(window, EPageModel(source));
    auto &session = ItemEditSession::instance();
    const auto base = session.current();
    auto next = base;
    ++next.serialNumber;
    QVERIFY(session.replaceWorking(next));
    for (int page = EItem; page <= EGenerate; ++page) {
      const char *buttons[] = {"tbtnItem", "tbtnTest", "tbtnFitting",
                               "tbtnGenerate"};
      auto *button = window.findChild<QToolButton *>(buttons[page - EItem]);
      QVERIFY(button);
      QCOMPARE(button->text().startsWith('*'), page == source);
    }
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Cancel}, observed);
      navigate(window, EPageModel(target));
    }
    QCOMPARE(observed.size(), 1);
    QCOMPARE(stack->currentIndex(), source);
    QVERIFY(session.current() == next);
    {
      auto answers = answerPrompts({QMessageBox::Discard}, observed);
      navigate(window, EPageModel(target));
    }
    QCOMPARE(observed.size(), 2);
    QCOMPARE(stack->currentIndex(), target);
    QVERIFY(session.current() == base);
    QVERIFY(!session.isDirty());
    navigate(window, EPageModel(source));
    next.serialNumber += 1;
    QVERIFY(session.replaceWorking(next));
    {
      auto answers = answerPrompts({QMessageBox::Save}, observed);
      navigate(window, EPageModel(target));
    }
    QCOMPARE(observed.size(), 3);
    QCOMPARE(stack->currentIndex(), target);
    QVERIFY(!session.isDirty());
    ItemPo loaded;
    QString error;
    QVERIFY(ItemRepository::instance().load(base.id, loaded, &error));
    QCOMPARE(loaded.serialNumber, next.serialNumber);
  }
  void failedSaveKeepsWorkingAndCurrentPage() {
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    QVERIFY(savedFixture());
    navigate(window, EGenerate);
    auto &session = ItemEditSession::instance();
    auto next = session.current();
    next.peaks[0].startPos = 20;
    QVERIFY(session.replaceWorking(next));
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget");
    QVERIFY(stack);
    auto other = makeDefaultItemPo();
    other.name = "duplicate";
    other.code = "duplicate";
    other.batchNumber = next.batchNumber;
    QString error;
    SaveResult saved;
    QVERIFY(ItemRepository::instance().save({}, other, saved, &error));
    next.code = other.code;
    QVERIFY(session.replaceWorking(next));
    QStringList observed;
    {
      auto answers =
          answerPrompts({QMessageBox::Save, QMessageBox::Ok}, observed);
      navigate(window, EHome);
    }
    QCOMPARE(observed.size(), 2);
    QCOMPARE(stack->currentIndex(), int(EGenerate));
    QVERIFY(session.current() == next);
    QVERIFY(session.isDirty());
  }
  void changedMethodWarnsOnSuccessfulLeave_data() {
    QTest::addColumn<bool>("closeWindow");
    QTest::addColumn<bool>("saveFromToolbar");
    QTest::newRow("switch") << false << false;
    QTest::newRow("close") << true << false;
    QTest::newRow("save-before-switch") << false << true;
  }
  void changedMethodWarnsOnSuccessfulLeave() {
    if (FLUORCALIBTOOL_LITE) QSKIP("Project page is unavailable in the lite edition.");
    QFETCH(bool, closeWindow);
    QFETCH(bool, saveFromToolbar);
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    QVERIFY(savedFixture(true));
    navigate(window, EItem);
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget");
    QVERIFY(stack);
    auto *method =
        stack->currentWidget()->findChild<QComboBox *>("cbbPeakType");
    QVERIFY(method);
    const auto &session = ItemEditSession::instance();
    QVERIFY(session.current().curves.first().coefficients.has_value());
    const int replacement = method->findData(0);
    QVERIFY(replacement >= 0 && replacement != method->currentIndex());
    method->setCurrentIndex(replacement);

    QStringList observed;
    {
      auto answers =
          answerPrompts({QMessageBox::Cancel, QMessageBox::Ok}, observed);
      if (closeWindow)
        QVERIFY(!window.close());
      else
        navigate(window, ETest);
    }
    QCOMPARE(observed.size(), 1);
    QVERIFY(!observed.first().contains(QString::fromUtf8("重新定标")));
    QCOMPARE(stack->currentIndex(), int(EItem));
    QVERIFY(session.isDirty());
    observed.clear();

    if (saveFromToolbar) {
      auto answers = answerPrompts({QMessageBox::Ok}, observed);
      QVERIFY(QMetaObject::invokeMethod(&window, "on_actionSave_triggered"));
      QVERIFY(observed.isEmpty());
      QVERIFY(!session.isDirty());
    }
    {
      QVector<QMessageBox::StandardButton> choices{QMessageBox::Ok,
                                                   QMessageBox::Ok};
      if (!saveFromToolbar)
        choices.prepend(QMessageBox::Save);
      auto answers = answerPrompts(choices, observed);
      if (closeWindow)
        QVERIFY(window.close());
      else
        navigate(window, ETest);
    }
    QCOMPARE(observed.size(), saveFromToolbar ? 1 : 2);
    QVERIFY(observed.last().contains(QString::fromUtf8("重新定标")));
    QVERIFY(!session.current().curves.first().coefficients.has_value());
    QVERIFY(!session.isDirty());

    if (!closeWindow) {
      QCOMPARE(stack->currentIndex(), int(ETest));
      observed.clear();
      auto answers =
          answerPrompts({QMessageBox::Ok, QMessageBox::Ok}, observed);
      navigate(window, EItem);
      navigate(window, ETest);
      QVERIFY(observed.isEmpty());
    }
  }
  void discardingChangedMethodSkipsRecalibrationWarning() {
    if (FLUORCALIBTOOL_LITE) QSKIP("Project page is unavailable in the lite edition.");
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    QVERIFY(savedFixture(true));
    navigate(window, EItem);
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget");
    QVERIFY(stack);
    auto *method =
        stack->currentWidget()->findChild<QComboBox *>("cbbPeakType");
    QVERIFY(method);
    const auto &session = ItemEditSession::instance();
    const auto originalMethod = session.current().peakAlgor;
    const int replacement = method->findData(0);
    QVERIFY(replacement >= 0 && replacement != method->currentIndex());
    method->setCurrentIndex(replacement);

    QStringList observed;
    auto answers =
        answerPrompts({QMessageBox::Discard, QMessageBox::Ok}, observed);
    navigate(window, ETest);
    QCOMPARE(observed.size(), 1);
    QVERIFY(!observed.first().contains(QString::fromUtf8("重新定标")));
    QCOMPARE(stack->currentIndex(), int(ETest));
    QCOMPARE(session.current().peakAlgor, originalMethod);
    QVERIFY(session.current().curves.first().coefficients.has_value());
    QVERIFY(!session.isDirty());
  }
  void closingCardPageUsesOneModulePrompt() {
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    QVERIFY(savedFixture());
    navigate(window, EGenerate);
    auto &session = ItemEditSession::instance();
    auto next = session.current();
    next.peaks[0].startPos = 20;
    QVERIFY(session.replaceWorking(next));
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Cancel}, observed);
      QVERIFY(!window.close());
    }
    QCOMPARE(observed.size(), 1);
    QVERIFY(session.isDirty());
    {
      auto answers = answerPrompts({QMessageBox::Discard}, observed);
      QVERIFY(window.close());
    }
    QVERIFY(!session.isDirty());
  }
  void cancelledAndFailedLeaveKeepMeasurementAcquisitionConnected() {
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    QVERIFY(savedFixture());
    navigate(window, ETest);
    auto &session = ItemEditSession::instance();
    const auto originalCode = session.current().code;
    auto next = session.current();
    next.peaks[0].startPos = 20;
    QVERIFY(session.replaceWorking(next));
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget");
    QVERIFY(stack);
    auto *page = qobject_cast<MeasPageWgt *>(stack->currentWidget());
    QVERIFY(page);
    auto *solutions = page->findChild<QListWidget *>("listSlobIndex");
    QVERIFY(solutions);
    solutions->setCurrentRow(2);
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Cancel}, observed);
      navigate(window, EHome);
    }
    QCOMPARE(stack->currentIndex(), int(ETest));
    QCOMPARE(solutions->currentRow(), 2);
    const auto acquire = [&] {
      QByteArray data(session.current().collectingPoints * 2, '\0');
      for (int i = 0; i < session.current().collectingPoints; ++i)
        qToLittleEndian<quint16>(i % 100 == 40 ? 1000 : 20,
                                 reinterpret_cast<uchar *>(data.data()) +
                                     i * 2);
      const int count = session.current().measurements.size();
      emit DeviceServer::instance().signalAcqReceivedFromDevice(
          data, session.current().collectingPoints, false,
          ClientOnlineDlg::selectedClient()
              .value_or(ClientInfo{})
              .serialNumber);
      QCOMPARE(session.current().measurements.size(), count + 1);
      QCOMPARE(session.current().measurements.last().solutionIndex, 1);
    };
    acquire();
    auto other = makeDefaultItemPo();
    other.code = "measure-duplicate";
    other.name = "other";
    other.batchNumber = session.current().batchNumber;
    SaveResult saved;
    QString error;
    QVERIFY(ItemRepository::instance().save({}, other, saved, &error));
    next = session.current();
    next.code = other.code;
    QVERIFY(session.replaceWorking(next));
    {
      auto answers =
          answerPrompts({QMessageBox::Save, QMessageBox::Ok}, observed);
      navigate(window, EHome);
    }
    QCOMPARE(stack->currentIndex(), int(ETest));
    QCOMPARE(solutions->currentRow(), 2);
    acquire();
    next = session.current();
    next.code = originalCode;
    QVERIFY(session.replaceWorking(next));
    QVERIFY(QMetaObject::invokeMethod(&window, "on_actionSave_triggered"));
    QVERIFY(!session.isDirty());
    QCOMPARE(solutions->currentRow(), 2);
    acquire();
  }
  void toolbarSaveKeepsMeasurementSelectionAndDeletePersists() {
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    const auto itemId = savedFixture();
    QVERIFY(itemId);
    navigate(window, ETest);
    auto &session = ItemEditSession::instance();
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget");
    QVERIFY(stack);
    auto *page = qobject_cast<MeasPageWgt *>(stack->currentWidget());
    QVERIFY(page);
    auto *samples = page->findChild<QListWidget *>("listSampType");
    auto *solutions = page->findChild<QListWidget *>("listSlobIndex");
    auto *data = page->findChild<QTableView *>("tableViewData");
    auto *result = page->findChild<QTableView *>("tableViewResult");
    QVERIFY(samples && solutions && data && result);
    solutions->setCurrentRow(4);
    const QByteArray signal(session.current().collectingPoints * 2, '\0');
    DeviceServer::instance().signalAcqReceivedFromDevice(
        signal, session.current().collectingPoints, false,
        ClientOnlineDlg::selectedClient().value_or(ClientInfo{}).serialNumber);
    QCOMPARE(session.current().measurements.size(), 1);
    QVERIFY(session.current().measurements[0].id < 0);
    data->setCurrentIndex(data->model()->index(0, 0));
    data->selectRow(0);
    QVERIFY(QMetaObject::invokeMethod(&window, "on_actionSave_triggered"));
    QVERIFY(!session.isDirty());
    QCOMPARE(stack->currentIndex(), int(ETest));
    QCOMPARE(samples->currentRow(), 0);
    QCOMPARE(solutions->currentRow(), 4);
    QCOMPARE(data->currentIndex().row(), 0);
    const auto recordId = session.current().measurements[0].id;
    QVERIFY(recordId > 0);
    for (auto *table : {data, result}) {
      QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
      QCOMPARE(table->model()->index(0, 0).data(Qt::UserRole).toLongLong(),
               recordId);
    }
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Yes}, observed);
      QVERIFY(QMetaObject::invokeMethod(page, "on_btnDelRows_clicked"));
    }
    QCOMPARE(observed.size(), 1);
    QVERIFY(session.current().measurements.isEmpty());
    QVERIFY(QMetaObject::invokeMethod(&window, "on_actionSave_triggered"));
    ItemPo loaded;
    QString error;
    QVERIFY2(ItemRepository::instance().load(itemId, loaded, &error),
             qPrintable(error));
    QVERIFY(loaded.measurements.isEmpty());
    DeviceServer::instance().signalAcqReceivedFromDevice(
        signal, session.current().collectingPoints, false,
        ClientOnlineDlg::selectedClient().value_or(ClientInfo{}).serialNumber);
    QCOMPARE(session.current().measurements.size(), 1);
    QCOMPARE(session.current().measurements[0].solutionIndex, 3);
  }
  void invalidTextCanContinueOrDiscardInItsModule() {
    if (FLUORCALIBTOOL_LITE) QSKIP("Project page is unavailable in the lite edition.");
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    QVERIFY(savedFixture());
    navigate(window, EItem);
    window.show();
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget");
    QVERIFY(stack);
    auto *page = qobject_cast<ItemPageWgt *>(stack->currentWidget());
    QVERIFY(page);
    auto *name = page->findChild<QLineEdit *>("letName");
    QVERIFY(name);
    const auto base = ItemEditSession::instance().current();
    const auto invalid = QString(31, QChar(0x4e00));
    name->setText(invalid);
    QMetaObject::invokeMethod(name, "textEdited", Q_ARG(QString, invalid));
    QVERIFY(page->isChangeData());
    auto *other = window.findChild<QToolButton *>("tbtnFitting");
    QVERIFY(!other->text().startsWith('*'));
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Cancel}, observed);
      navigate(window, ETest);
    }
    QCOMPARE(observed.size(), 1);
    QCOMPARE(stack->currentIndex(), int(EItem));
    QVERIFY(observed.first().contains(QString::fromUtf8("项目名称")));
    QCOMPARE(observed.first(), QString::fromUtf8("项目名称超出1个字符。"));
    QVERIFY(!observed.first().startsWith("name:"));
    QCOMPARE(name->text(), invalid);
    QCOMPARE(name->selectedText(), invalid);
    QCOMPARE(window.focusWidget(), static_cast<QWidget *>(name));
    {
      auto answers = answerPrompts({QMessageBox::Discard}, observed);
      navigate(window, ETest);
    }
    QCOMPARE(observed.size(), 2);
    QCOMPARE(stack->currentIndex(), int(ETest));
    QVERIFY(ItemEditSession::instance().current() == base);
    QVERIFY(!ItemEditSession::instance().isDirty());
  }
  void sameModuleClickPreservesPendingTextWithoutPrompt() {
    if (FLUORCALIBTOOL_LITE) QSKIP("Project page is unavailable in the lite edition.");
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    QVERIFY(savedFixture());
    navigate(window, EItem);
    auto *name =
        window.findChild<ItemPageWgt *>()->findChild<QLineEdit *>("letName");
    name->clear();
    QMetaObject::invokeMethod(name, "textEdited", Q_ARG(QString, QString()));
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Cancel}, observed);
    navigate(window, EItem);
    QVERIFY(observed.isEmpty());
    QVERIFY(name->text().isEmpty());
  }
  void discardedNewItemReturnsHomeInsteadOfEmptyDocumentPage() {
    if (FLUORCALIBTOOL_LITE) QSKIP("Project page is unavailable in the lite edition.");
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    navigate(window, EItem);
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Discard}, observed);
    navigate(window, ETest);
    QCOMPARE(observed.size(), 1);
    QCOMPARE(
        window.findChild<QStackedWidget *>("stackedWidget")->currentIndex(),
        int(EHome));
    QVERIFY(!ItemEditSession::instance().hasItem());
  }
  void toolbarProjectSaveValidatesWithoutLeavePrompt() {
    if (FLUORCALIBTOOL_LITE) QSKIP("Project page is unavailable in the lite edition.");
    MainWindow window(nullptr, databaseDirectory.path());
    // These tests inject document frames; live instruments belong to the loopback workflow tests.
    DeviceServer::instance().stop();
    const auto id = savedFixture();
    QVERIFY(id);
    navigate(window, EItem);
    auto *page = window.findChild<ItemPageWgt *>();
    auto *name = page->findChild<QLineEdit *>("letName");
    window.show();
    name->setFocus();
    QTRY_VERIFY(name->hasFocus());
    name->selectAll();
    QTest::keyClicks(name, "ValidName");
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Cancel}, observed);
    QVERIFY(QMetaObject::invokeMethod(&window, "on_actionSave_triggered"));
    QVERIFY(observed.isEmpty());
    QVERIFY(!ItemEditSession::instance().isDirty());
    QVERIFY(!page->isChangeData());
    ItemPo loaded;
    QString error;
    QVERIFY(ItemRepository::instance().load(id, loaded, &error));
    QCOMPARE(loaded.name, QString("ValidName"));
    QCOMPARE(
        window.findChild<QStackedWidget *>("stackedWidget")->currentIndex(),
        int(EItem));
    name->setText(QString(31, QChar(0x4e00)));
    QMetaObject::invokeMethod(name, "textEdited", Q_ARG(QString, name->text()));
    QVERIFY(QMetaObject::invokeMethod(&window, "on_actionSave_triggered"));
    QCOMPARE(observed.size(), 1);
    QCOMPARE(name->text(), QString(31, QChar(0x4e00)));
    QVERIFY(page->isChangeData());
    QVERIFY(window.statusBar()->currentMessage() !=
            QString::fromUtf8("保存成功"));
  }
  void legacyOverlongUnitIsDisplayedWithoutTruncation() {
    QVERIFY(savedFixture());
    auto &session = ItemEditSession::instance();
    auto document = session.current();
    document.subItems[0].unit = "12345678901";
    QVERIFY(session.replaceWorking(document));
    ItemPageWgt page;
    auto *tabs = page.findChild<QTabWidget *>("tabWidget");
    auto *unit = tabs->currentWidget()->findChild<QLineEdit *>("letUnit");
    QCOMPARE(unit->text(), document.subItems[0].unit);
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Cancel}, observed);
    QVERIFY(!page.onLeave(ETest));
    QCOMPARE(unit->selectedText(), document.subItems[0].unit);
    QCOMPARE(observed.first(), QString::fromUtf8("单位超出1个字符。"));
  }
  void projectSubItemErrorSelectsItsTabAndUnit() {
    QVERIFY(savedFixture());
    auto &session = ItemEditSession::instance();
    auto next = session.current();
    TemporaryIdAllocator ids(next);
    next.subItems.append(
        SubItemPo{ids.next(), "second", QString(11, QChar(0x4e00))});
    QVERIFY(session.replaceWorking(next));
    ItemPageWgt page;
    page.onEnter(EHome);
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Cancel}, observed);
    QVERIFY(!page.onLeave(ETest));
    auto *tabs = page.findChild<QTabWidget *>("tabWidget");
    QCOMPARE(tabs->currentIndex(), 1);
    QCOMPARE(tabs->currentWidget()
                 ->findChild<QLineEdit *>("letUnit")
                 ->selectedText(),
             QString(11, QChar(0x4e00)));
    QVERIFY(observed.first().contains(QString::fromUtf8("单位")));
  }
  void newDialogChecksMetadataAndLeavesImportedConfigurationAlone() {
    NewItemDlg dialog;
    auto imported = makeDefaultItemPo();
    imported.name = QString(31, QChar(0x4e00));
    imported.code = "imported";
    imported.batchNumber = QString("meta%1").arg(++serial);
    imported.subItems[0].unit = QString::fromUtf8("不能在这个窗口修改的单位");
    dialog.setImportedItem(imported);
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Ok}, observed);
    QVERIFY(QMetaObject::invokeMethod(&dialog, "on_btnOk_clicked"));
    QCOMPARE(observed.size(), 1);
    QVERIFY(observed.first().contains(QString::fromUtf8("项目名称")));
    auto *name = dialog.findChild<QLineEdit *>("letName");
    QCOMPARE(name->selectedText(), imported.name);
    name->setText("Short");
    QVERIFY(QMetaObject::invokeMethod(&dialog, "on_btnOk_clicked"));
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(dialog.document().subItems[0].unit, imported.subItems[0].unit);
  }
  void namesAcceptThirtyCharactersAndSlash_data() {
    QTest::addColumn<QString>("text");
    QTest::newRow("ascii") << QString(30, QLatin1Char('a'));
    QTest::newRow("chinese") << QString(30, QChar(0x4e00));
    QTest::newRow("slash") << QString(25, QChar(0x4e00)) +
                                  QString::fromUtf8("检测/项目");
    const uint extended = 0x20000;
    QTest::newRow("extended-chinese")
        << QString::fromUcs4(&extended, 1).repeated(30);
  }
  void namesAcceptThirtyCharactersAndSlash() {
    QFETCH(QString, text);
    QCOMPARE(text.toUcs4().size(), 30);
    QVERIFY(savedFixture());
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Ok}, observed);
    NewItemDlg dialog;
    auto *newName = dialog.findChild<QLineEdit *>("letName");
    newName->setText(text);
    dialog.findChild<QLineEdit *>("letCode")->setText(
        QString("n%1").arg(++serial));
    dialog.findChild<QLineEdit *>("letBatch")
        ->setText(QString("chars%1").arg(serial));
    QCOMPARE(newName->text(), text);
    QVERIFY(newName->hasAcceptableInput());
    QVERIFY(QMetaObject::invokeMethod(&dialog, "on_btnOk_clicked"));
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    ItemPageWgt page;
    auto *name = page.findChild<QLineEdit *>("letName");
    name->setText(text);
    QVERIFY(name->hasAcceptableInput());
    QMetaObject::invokeMethod(name, "textEdited", Q_ARG(QString, text));
    auto *tabs = page.findChild<QTabWidget *>("tabWidget");
    auto *subName = tabs->currentWidget()->findChild<QLineEdit *>("letName");
    subName->setText(text);
    QCOMPARE(subName->text(), text);
    QVERIFY(subName->hasAcceptableInput());
    QVERIFY(page.save());
    QVERIFY(observed.isEmpty());
    QCOMPARE(ItemEditSession::instance().current().name, text);
    QCOMPARE(ItemEditSession::instance().current().subItems[0].name, text);
  }
  void paginationDoesNotMutateCurrentDocument() {
    QString error;
    auto &repository = ItemRepository::instance();
    const auto initialCount = repository.count(&error);
    QVERIFY(error.isEmpty());
    for (int i = 0; i < 3; ++i) {
      auto document = makeDefaultItemPo();
      document.name = QString("n%1").arg(i);
      document.code = QString("c%1").arg(i);
      document.batchNumber = "batch";
      SaveResult result;
      QVERIFY2(repository.save({}, document, result, &error),
               qPrintable(error));
    }
    ItemModel model(repository);
    model.setPageSize(1);
    model.fetchFirstPage();
    const auto before = ItemEditSession::instance().current();
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.pageCount(), int(initialCount + 3));
    QVERIFY(!(model.flags(model.index(0, 0)) & Qt::ItemIsEditable));
    QVERIFY(!model.setData(model.index(0, 2), "changed"));
    model.nextPage();
    model.lastPage();
    model.refresh();
    QVERIFY(ItemEditSession::instance().current() == before);
    QCOMPARE(model.columnCount(), 6);
  }
};
int main(int argc, char **argv) {
  // Prompt automation needs QWidget dialogs rather than macOS native panels.
  QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
  QApplication application(argc, argv);
  // Finish Cocoa's first event-loop initialization before prompt timers can
  // close a modal dialog while the platform is still creating its session.
  QCoreApplication::processEvents();
  ProjectDocumentUiTest test;
  return QTest::qExec(&test, argc, argv);
}
#include "ProjectDocumentUiTest.moc"
