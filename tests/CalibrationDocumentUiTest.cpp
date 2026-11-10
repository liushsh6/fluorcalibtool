#include "database/po/ItemPo.h"
#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "widgets/dialog/CalibrationConfigDlg.h"
#include "widgets/page/CalibPageWgt.h"
#include "widgets/widget/SubItemWgt.h"
#include "widgets/widget/TableViewClipboard.h"
#include <QClipboard>
#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QtTest>
#include <cmath>

class CalibrationDocumentUiTest : public QObject {
  Q_OBJECT
  QTemporaryDir m_directory;
  static ItemPo fixture() {
    auto doc = makeDefaultItemPo();
    doc.name = QStringLiteral("Reagent");
    FittingPo curve;
    curve.id = TemporaryIdAllocator(doc).next();
    curve.name = QStringLiteral("Curve");
    doc.curves.append(curve);
    return doc;
  }
  static void pasteCalibrationRows(QTableView *table, const QString &text,
                                   int firstRow = 0) {
    table->selectionModel()->clearSelection();
    table->setCurrentIndex(table->model()->index(firstRow, 0));
    QApplication::clipboard()->setText(text);
    QTest::keyClick(table, Qt::Key_V, Qt::ControlModifier);
  }
private slots:
  void initTestCase() {
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(m_directory.filePath("ui.db"),
                                               &error),
             qPrintable(error));
    TableViewClipboard::install(qApp);
  }
  void cleanup() { ItemEditSession::instance().clear(); }
  void clipboardBlankRowsStayAbsentWhenFittingAndSaving() {
    auto input = fixture();
    input.name = input.code = QStringLiteral("ClipboardBlankRows");
    input.batchNumber = QStringLiteral("ui");
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    QVERIFY(table);
    pasteCalibrationRows(table, QStringLiteral("0\t0\n\t\n1\t3\n \t \n2\t5"));
    const auto points = session.current().curves.first().points;
    QCOMPARE(points.size(), 3);
    QCOMPARE(points[0].concentration, 0.0);
    QCOMPARE(points[0].response, 0.0);
    QCOMPARE(points[1].concentration, 1.0);
    QCOMPARE(points[1].response, 3.0);
    QCOMPARE(points[2].concentration, 2.0);
    QCOMPARE(points[2].response, 5.0);
    page.findChild<QPushButton *>("btnFitting")->click();
    const auto &fitted = session.current().curves.first();
    QVERIFY(fitted.coefficients.has_value());
    QCOMPARE(fitted.coefficients->scalars[0], 2.5f);
    QVERIFY(std::abs(fitted.coefficients->scalars[1] - 1.0f / 6.0f) < 1e-6f);
    page.save();
    QVERIFY(!session.isDirty());
    ItemPo loaded;
    QString error;
    QVERIFY2(
        ItemRepository::instance().load(session.current().id, loaded, &error),
        qPrintable(error));
    QCOMPARE(loaded.curves.first().points.size(), 3);
    QCOMPARE(loaded.curves.first().points[0].concentration, 0.0);
    QCOMPARE(loaded.curves.first().points[0].response, 0.0);
    QCOMPARE(loaded.curves.first().points[1].concentration, 1.0);
    QCOMPARE(loaded.curves.first().points[1].response, 3.0);
    QCOMPARE(loaded.curves.first().points[2].concentration, 2.0);
    QCOMPARE(loaded.curves.first().points[2].response, 5.0);
    QVERIFY(loaded.curves.first().coefficients.has_value());
    QCOMPARE(loaded.curves.first().coefficients->scalars[0], 2.5f);
  }
  void clipboardBlankRowKeepsFollowingSavedPointIdentities() {
    auto input = fixture();
    input.name = input.code = QStringLiteral("ClipboardPointIds");
    input.batchNumber = QStringLiteral("ui");
    input.curves[0].points = {{0, 1}, {1, 3}, {2, 5}};
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    QString error;
    QVERIFY2(session.commit(&error), qPrintable(error));
    const auto original = session.current().curves.first().points;
    QVERIFY(original[1].id > 0);
    QVERIFY(original[2].id > 0);
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    QVERIFY(table);
    pasteCalibrationRows(table, QStringLiteral("\t"));
    const auto points = session.current().curves.first().points;
    QCOMPARE(points.size(), 2);
    QCOMPARE(points[0].id, original[1].id);
    QCOMPARE(points[0].concentration, 1.0);
    QCOMPARE(points[0].response, 3.0);
    QCOMPARE(points[1].id, original[2].id);
    QCOMPARE(points[1].concentration, 2.0);
    QCOMPARE(points[1].response, 5.0);
    page.save();
    QVERIFY(!session.isDirty());
    ItemPo loaded;
    QVERIFY2(
        ItemRepository::instance().load(session.current().id, loaded, &error),
        qPrintable(error));
    QCOMPARE(loaded.curves.first().points.size(), 2);
    QCOMPARE(loaded.curves.first().points[0].id, original[1].id);
    QCOMPARE(loaded.curves.first().points[1].id, original[2].id);
  }
  void invalidClipboardRowDoesNotPublish_data() {
    QTest::addColumn<QString>("text");
    QTest::newRow("missing-response") << QStringLiteral("3\t");
    QTest::newRow("missing-concentration") << QStringLiteral("\t7");
    QTest::newRow("invalid-concentration") << QStringLiteral("bad\t7");
    QTest::newRow("invalid-response") << QStringLiteral("3\tbad");
    QTest::newRow("nan") << QStringLiteral("3\tnan");
    QTest::newRow("infinity") << QStringLiteral("inf\t7");
    QTest::newRow("overflow") << QStringLiteral("3\t1e9999");
  }
  void invalidClipboardRowDoesNotPublish() {
    QFETCH(QString, text);
    auto input = fixture();
    input.curves[0].points = {{1, 3}, {2, 5}};
    calibfit::PcModelAdapter model;
    QVERIFY(model.fit(calibfit::FittingAlgo::Linear, {1, 2}, {3, 5}));
    input.curves[0].coefficients = model.coefficients();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    const auto original = session.current();
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    QVERIFY(table);
    QSignalSpy changed(&session, &ItemEditSession::itemChanged);
    pasteCalibrationRows(table, text, 2);
    QVERIFY(session.current() == original);
    QCOMPARE(changed.count(), 0);
    QTimer::singleShot(0, [] {
      if (auto *box =
              qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        box->accept();
    });
    page.findChild<QPushButton *>("btnFitting")->click();
    QVERIFY(session.current() == original);
    QCOMPARE(changed.count(), 0);
  }
  void clearingPointsPublishesValueListAndKeepsLastFit() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.points = {{1, 3}, {2, 5}, {3, 7}};
    calibfit::PcModelAdapter model;
    QVERIFY(model.fit(calibfit::FittingAlgo::Linear, {1, 2, 3}, {3, 5, 7}));
    curve.coefficients = model.coefficients();
    ItemEditSession::instance().create(input);
    QToolButton button;
    CalibPageWgt page;
    page.bindButton(QStringLiteral("Calib"), &button);
    page.onEnter(EItem);
    page.findChild<QPushButton *>("btnClearFP")->click();
    const auto &result = ItemEditSession::instance().current().curves.first();
    QVERIFY(result.points.isEmpty());
    QVERIFY(result.coefficients.has_value());
    QCOMPARE(result.coefficients->scalars[0], model.coefficients().scalars[0]);
  }
  void autoSortPublishesOrderedPointValues() {
    auto input = fixture();
    input.curves[0].points = {{3, 7}, {1, 3}, {2, 5}};
    ItemEditSession::instance().create(input);
    QToolButton button;
    CalibPageWgt page;
    page.bindButton(QStringLiteral("Calib"), &button);
    page.onEnter(EItem);
    page.findChild<QPushButton *>("btnAutoSort")->click();
    const auto &points =
        ItemEditSession::instance().current().curves.first().points;
    QCOMPARE(points.size(), 3);
    QCOMPARE(points[0].concentration, 1.0);
    QCOMPARE(points[0].response, 3.0);
    QCOMPARE(points[2].concentration, 3.0);
    QCOMPARE(points[2].response, 7.0);
  }
  void openingDraftDoesNotTruncatePointValues() {
    auto input = fixture();
    for (int i = 0; i < 17; ++i)
      input.curves[0].points.append({double(i), double(i * 2)});
    ItemEditSession::instance().create(input);
    QToolButton button;
    CalibPageWgt page;
    page.bindButton(QStringLiteral("Calib"), &button);
    page.onEnter(EItem);
    QVERIFY(page.onLeave(ETest));
    QCOMPARE(ItemEditSession::instance().current().curves.first().points.size(),
             17);
  }
  void curveSelectionSurvivesUnrelatedRowRemoval() {
    auto input = fixture();
    auto second = input.curves.first();
    second.id = TemporaryIdAllocator(input).next();
    second.name = QStringLiteral("Second");
    input.curves.append(second);
    ItemEditSession::instance().create(input);
    QToolButton button;
    CalibPageWgt page;
    page.bindButton(QStringLiteral("Calib"), &button);
    page.onEnter(EItem);
    auto *list = page.findChild<QListWidget *>("listSubItem");
    list->setCurrentRow(1);
    auto next = ItemEditSession::instance().current();
    next.curves.removeAt(0);
    QVERIFY(ItemEditSession::instance().replaceWorking(next));
    QCOMPARE(list->currentItem()->data(Qt::UserRole).toLongLong(), second.id);
  }
  void failedFitPreservesSuccessfulCoefficients() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.points = {{1, 3}, {2, 5}, {3, 7}};
    calibfit::PcModelAdapter original;
    QVERIFY(original.fit(calibfit::FittingAlgo::Linear, {1, 2, 3}, {3, 5, 7}));
    curve.coefficients = original.coefficients();
    ItemEditSession::instance().create(input);
    QToolButton button;
    CalibPageWgt page;
    page.bindButton(QStringLiteral("Calib"), &button);
    page.onEnter(EItem);
    auto *model = page.findChild<QTableView *>("tableViewCalib")->model();
    model->setData(model->index(1, 0), 1.0);
    model->setData(model->index(2, 0), 1.0);
    QTimer::singleShot(0, [] {
      if (auto *box =
              qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        box->accept();
    });
    page.findChild<QPushButton *>("btnFitting")->click();
    const auto &result = ItemEditSession::instance().current().curves.first();
    QVERIFY(result.coefficients.has_value());
    QCOMPARE(result.coefficients->scalars[0],
             original.coefficients().scalars[0]);
    QCOMPARE(result.coefficients->scalars[1],
             original.coefficients().scalars[1]);
  }
  void logisticIterationLimitExplainsFailure() {
    auto input = fixture();
    input.curves[0].points = {{1, 2}, {2, 3}, {3, 4}, {4, 6}, {5, 9}};
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *algorithms = page.findChild<QComboBox *>("cbbFittingAlgo");
    QVERIFY(algorithms);
    const int logistic5P =
        algorithms->findText(QStringLiteral("8.逻辑斯蒂5参数"));
    QVERIFY(logistic5P >= 0);
    algorithms->setCurrentIndex(logistic5P);
    QString failureMessage;
    QTimer::singleShot(0, [&failureMessage] {
      if (auto *box =
              qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
        failureMessage = box->text();
        box->accept();
      }
    });
    page.findChild<QPushButton *>("btnFitting")->click();
    QVERIFY2(failureMessage.contains(QStringLiteral("迭代次数上限")),
             qPrintable(failureMessage));
    QVERIFY2(failureMessage.contains(QStringLiteral("200")),
             qPrintable(failureMessage));
    QVERIFY2(failureMessage.contains(QStringLiteral("尚未收敛")),
             qPrintable(failureMessage));
    QVERIFY(!session.current().curves.first().coefficients.has_value());
  }
  void detectionItemEditsDoNotMutateInput() {
    SubItemPo input;
    input.id = -7;
    input.name = QStringLiteral("Original");
    SubItemWgt widget;
    widget.setDetectionItem(input);
    widget.findChild<QLineEdit *>("letName")->setText(QStringLiteral("Edited"));
    QCOMPARE(input.name, QStringLiteral("Original"));
    QCOMPARE(widget.detectionItem().name, QStringLiteral("Edited"));
    QCOMPARE(widget.detectionItem().id, EntityId(-7));
  }
  void rejectedDialogDoesNotMutateInput() {
    const auto input = fixture();
    auto original = input;
    CalibrationConfigDlg dialog(input);
    dialog.findChild<QLineEdit *>("editProfileName")
        ->setText(QStringLiteral("Changed"));
    dialog.findChild<QPushButton *>("btnAddProfile")->click();
    dialog.reject();
    QVERIFY(input == original);
  }
  void acceptedDialogReturnsPartialBindingWithStableIds() {
    const auto input = fixture();
    CalibrationConfigDlg dialog(input);
    auto *table = dialog.findChild<QTableWidget *>("bindingMatrix");
    QVERIFY(table->rowCount() > 0);
    qobject_cast<QComboBox *>(table->cellWidget(0, 2))->setCurrentIndex(1);
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    const auto result = dialog.document();
    QCOMPARE(result.bindings.size(), 1);
    QCOMPARE(result.bindings.first().curveId, input.curves.first().id);
    QVERIFY(!result.bindings.first().rangeProfileId);
    QVERIFY(input.bindings.isEmpty());
  }
  void clearingBothSidesRemovesBinding() {
    auto input = fixture();
    input.bindings.append(
        {input.subItems.first().id, input.sampleTypes.first().id,
         input.curves.first().id, input.rangeProfiles.first().id});
    CalibrationConfigDlg dialog(input);
    auto *table = dialog.findChild<QTableWidget *>("bindingMatrix");
    qobject_cast<QComboBox *>(table->cellWidget(0, 2))->setCurrentIndex(0);
    qobject_cast<QComboBox *>(table->cellWidget(0, 3))->setCurrentIndex(0);
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QVERIFY(dialog.document().bindings.isEmpty());
  }
  void referencedProfileCannotBeRemoved() {
    auto input = fixture();
    input.bindings.append({input.subItems.first().id,
                           input.sampleTypes.first().id,
                           {},
                           input.rangeProfiles.first().id});
    CalibrationConfigDlg dialog(input);
    QTimer::singleShot(0, [] {
      if (auto *box =
              qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        box->accept();
    });
    dialog.findChild<QPushButton *>("btnDeleteProfile")->click();
    QCOMPARE(dialog.findChild<QListWidget *>("referenceRangeLibrary")->count(),
             1);
  }
  void deletingRangeUsesValueOrder() {
    auto input = fixture();
    CalibrationConfigDlg dialog(input);
    auto *table = dialog.findChild<QTableWidget *>("rangeRows");
    QCOMPARE(table->rowCount(), 6);
    table->selectRow(1);
    dialog.findChild<QPushButton *>("btnRemoveRow")->click();
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    const auto result = dialog.document();
    QCOMPARE(result.rangeProfiles.first().ranges.size(), 5);
    QCOMPARE(result.rangeProfiles.first().ranges.at(1).minValue, 20.0);
    QCOMPARE(result.rangeProfiles.first().id, input.rangeProfiles.first().id);
  }
};
QTEST_MAIN(CalibrationDocumentUiTest)
#include "CalibrationDocumentUiTest.moc"
