#include "edition.hpp"
#include "database/codec/ItemPackageCodec.h"
#include "database/show/ItemInfoHtmlRenderer.h"
#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "public/network/DeviceServer.h"
#include "public/qrcode/QrCodeSrv.h"
#include "widgets/page/CardPageWgt.h"
#include "widgets/page/HomePageWgt.h"
#include "widgets/page/MeasPageWgt.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/dialog/QrExportDlg.h"
#include <QPlainTextEdit>
#include <QAbstractButton>
#include <QAbstractItemModelTester>
#include "widgets/model/MeasurementTableModel.h"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHeaderView>
#include <QGridLayout>
#include <QChartView>
#include <QLabel>
#include <QLineEdit>
#include <QLineSeries>
#include <QListWidget>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScopeGuard>
#include <QScrollBar>
#include <QSpinBox>
#include <QTableView>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimer>
#include <QtEndian>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <memory>

namespace {
MeasurementTableModel *measurementModel(QTableView *view) {
  return qobject_cast<MeasurementTableModel *>(view->model());
}
int resultColumn(QTableView *view, int column) {
  return measurementModel(view)->resultColumn(column);
}
bool hasDarkLabelText(const QImage &label) {
  for (int y = 0; y < label.height(); ++y)
    for (int x = label.width() / 2; x < label.width(); ++x)
      if (qGray(label.pixel(x, y)) < 128)
        return true;
  return false;
}
} // namespace

class MeasDocumentUiTest : public QObject {
  Q_OBJECT
  QTemporaryDir directory;
  std::unique_ptr<QTimer>
  answerPrompts(QVector<QMessageBox::StandardButton> answers,
                QStringList &observed) {
    auto timer = std::make_unique<QTimer>();
    connect(timer.get(), &QTimer::timeout, this,
            [answers, &observed]() mutable {
              if (answers.isEmpty())
                return;
              for (auto *widget : QApplication::topLevelWidgets()) {
                auto *box = qobject_cast<QMessageBox *>(widget);
                if (!box || !box->isVisible())
                  continue;
                observed.append(box->text());
                const auto answer = answers.takeFirst();
                if (auto *button = box->button(answer))
                  button->click();
                else
                  box->reject();
                return;
              }
            });
    timer->start(0);
    return timer;
  }
  void discardAndLeave(IPageWidget &page) {
    QStringList observed;
    auto answers = answerPrompts({QMessageBox::Discard}, observed);
    QVERIFY(page.onLeave(EHome));
  }
  static QByteArray signal() {
    QByteArray bytes(600 * 2, 0);
    for (int i = 0; i < 6; ++i)
      qToLittleEndian<quint16>(50 + i * 10,
                               reinterpret_cast<uchar *>(bytes.data()) +
                                   (i * 100 + 40) * 2);
    return bytes;
  }
  static ItemPo fixture() {
    auto doc = makeDefaultItemPo();
    TemporaryIdAllocator ids(doc);
    doc.name = "Measure";
    doc.code = "M";
    doc.batchNumber = "B";
    doc.collectingPoints = 600;
    doc.peakAlgor = qint64(PeakAlgor::PCM_FluorAverage);
    doc.isRemoveBase = false;
    doc.subItems.clear();
    doc.sampleTypes.clear();
    doc.peaks.clear();
    doc.curves.clear();
    doc.rangeProfiles.clear();
    doc.bindings.clear();
    for (int i = 0; i < 6; ++i)
      doc.peaks.append(
          {static_cast<PeakType>(i), i * 100 + 5, i * 100 + 75, 1});
    for (int i = 0; i < 2; ++i)
      doc.sampleTypes.append({ids.next(), static_cast<SampType>(i)});
    RangeProfilePo range;
    range.id = ids.next();
    range.name = "Gap";
    range.ranges = {{0, 25, "low", true}, {75, 100, "high", false}};
    doc.rangeProfiles.append(range);
    for (int i = 0; i < 5; ++i) {
      SubItemPo sub;
      sub.id = ids.next();
      sub.name = i == 0 ? QStringLiteral("a,\"b") : QString("S%1").arg(i);
      sub.formulaType = qint64(FormulaType::P1Only);
      sub.p1 = qint64(PeakType::PT_C);
      doc.subItems.append(sub);
      FittingPo curve;
      curve.id = ids.next();
      curve.name = QString("C%1").arg(i);
      curve.lineMin = i == 2 ? 60 : 0;
      curve.lineMax = i == 1 ? 40 : 100;
      curve.coefficients = calibfit::Coefficients{};
      curve.coefficients->scalar_count = 2;
      curve.coefficients->scalars[0] = 1;
      doc.curves.append(curve);
      for (const auto &sample : doc.sampleTypes)
        doc.bindings.append({sub.id, sample.id, curve.id, range.id});
    }
    for (int i = 0; i < 2; ++i)
      doc.measurements.append(
          {ids.next(), doc.sampleTypes[i].id, i, QByteArray(4, 0) + signal()});
    return doc;
  }
private slots:
  void savedRowsKeepIdentitySelectionAndCanBeDeleted_data() {
    QTest::addColumn<bool>("pageSave");
    QTest::newRow("session-commit") << false;
    QTest::newRow("page-save") << true;
  }
  void savedRowsKeepIdentitySelectionAndCanBeDeleted() {
    QFETCH(bool, pageSave);
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.name = doc.code = pageSave ? "MP" : "MC";
    doc.measurements.clear();
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *samples = page.findChild<QListWidget *>("listSampType");
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    auto *data = page.findChild<QTableView *>("tableViewData");
    auto *result = page.findChild<QTableView *>("tableViewResult");
    auto *chart = page.findChild<QtCharts::QChartView *>();
    QVERIFY(samples && solutions && data && result && chart);
    QAbstractItemModelTester modelTester(
        data->model(), QAbstractItemModelTester::FailureReportingMode::QtTest);
    QCOMPARE(data->model(), result->model());
    QCOMPARE(data->selectionModel(), result->selectionModel());
    samples->setCurrentRow(1);
    solutions->setCurrentRow(3);
    DeviceServer::instance().signalAcqReceivedFromDevice(signal(), 600, false,
                                                         {});
    QCOMPARE(session.current().measurements.size(), 1);
    const auto temporary = session.current().measurements[0].id;
    QVERIFY(temporary < 0);
    data->setCurrentIndex(data->model()->index(0, 0));
    data->selectRow(0);
    QPointer<QtCharts::QLineSeries> wave;
    for (auto *series : chart->chart()->series())
      if (auto *line = qobject_cast<QtCharts::QLineSeries *>(series))
        if (line->count() == 600)
          wave = line;
    QVERIFY(wave);
    const auto selectedPen = wave->pen();
    QString error;
    if (pageSave)
      QVERIFY(page.save());
    else
      QVERIFY2(session.commit(&error), qPrintable(error));
    QVERIFY(!session.isDirty());
    const auto saved = session.current().measurements[0].id;
    QVERIFY(saved > 0);
    for (auto *table : {data, result}) {
      for (int col = 0; col < table->model()->columnCount(); ++col)
        QCOMPARE(table->model()->index(0, col).data(Qt::UserRole).toLongLong(),
                 saved);
      QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
    }
    QCOMPARE(data->currentIndex().row(), 0);
    QCOMPARE(samples->currentRow(), 1);
    QCOMPARE(solutions->currentRow(), 3);
    QVERIFY(wave); // Saving must retain the existing chart and its selection.
    QCOMPARE(wave->pen(), selectedPen);
    QCOMPARE(wave->at(40), QPointF(40, 50));
    // The formula signal must not depend on inverse calibration coefficients.
    doc = session.current();
    doc.curves[0].coefficients->scalars[0] = 2;
    QVERIFY(session.replaceWorking(doc));
    QVERIFY(QMetaObject::invokeMethod(&page, "onSwitchRawData"));
    QCOMPARE(measurementModel(result)->resultColumnCount(), 11);
    QCOMPARE(
        result->model()->index(0, resultColumn(result, 0)).data().toDouble(),
        50.0);
    QCOMPARE(data->model()->index(0, 0).data(Qt::UserRole).toLongLong(), saved);
    data->selectRow(0);
    QCOMPARE(data->selectionModel()->selectedRows().size(), 1);
    QTimer::singleShot(0, [] {
      for (auto *widget : QApplication::topLevelWidgets())
        if (auto *box = qobject_cast<QMessageBox *>(widget))
          if (auto *yes = box->button(QMessageBox::Yes))
            yes->click();
    });
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnDelRows_clicked"));
    QVERIFY(session.current().measurements.isEmpty());
    QCOMPARE(data->model()->rowCount(), 0);
    QCOMPARE(result->model()->rowCount(), 0);
    for (auto *series : chart->chart()->series())
      if (auto *line = qobject_cast<QtCharts::QLineSeries *>(series))
        QVERIFY(line->count() != 600);
    QVERIFY2(session.commit(&error), qPrintable(error));
    ItemPo loaded;
    QVERIFY(
        ItemRepository::instance().load(session.current().id, loaded, &error));
    QVERIFY(loaded.measurements.isEmpty());
    DeviceServer::instance().signalAcqReceivedFromDevice(signal(), 600, false,
                                                         {});
    QCOMPARE(session.current().measurements.size(), 1);
    QCOMPARE(session.current().measurements[0].sampleTypeId,
             session.current().sampleTypes[1].id);
    QCOMPARE(session.current().measurements[0].solutionIndex, 2);
    discardAndLeave(page);
  }
  void initTestCase() {
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(directory.filePath("measure.db"),
                                               &error),
             qPrintable(error));
  }
  void init() { ItemEditSession::instance().create(fixture()); }
  void cleanup() { ItemEditSession::instance().clear(); }
  void solutionMeansUseSelectedSampleAndProjectFormula() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.measurements.clear();
    doc.subItems[0].p1 = qint64(PeakType::PT_T1);
    doc.subItems[0].p2 = qint64(PeakType::PT_C);
    doc.subItems[0].formulaType = qint64(FormulaType::P1OverP2);
    TemporaryIdAllocator ids(doc);
    auto wave = signal();
    auto add = [&](int sample, int solution, quint16 peak) {
      qToLittleEndian<quint16>(peak,
          reinterpret_cast<uchar *>(wave.data()) + 140 * 2);
      doc.measurements.append({ids.next(), doc.sampleTypes[sample].id,
                               solution, QByteArray(4, 0) + wave});
    };
    add(0, 2, 100);
    add(0, 0, 50);
    add(0, 2, 200);
    add(1, 0, 200);
    add(0, 19, 150);
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    QVERIFY(solutions);
    QCOMPARE(solutions->count(), 21); // All solutions + 20 numbered solutions.
    QCOMPARE(solutions->item(20)->text(), QCoreApplication::translate("MeasPageWgt", "溶液%1").arg(20));
    solutions->setCurrentRow(1); // Transfer ignores the current solution filter.
    QVector<QVector<double>> means;
    QString error;
    QVERIFY2(page.solutionMeanResponses({0, 1}, means, &error), qPrintable(error));
    QCOMPARE(means.size(), 2);
    QCOMPARE(means[0].size(), 20);
    QCOMPARE(means[0][19], 3.0);
    QCOMPARE(means[0][0], 1.0);
    QVERIFY(std::isnan(means[0][1]));
    QCOMPARE(means[0][2], 3.0);
    QCOMPARE(means[1][2], 50.0);
    page.findChild<QListWidget *>("listSampType")->setCurrentRow(1);
    QVERIFY(page.solutionMeanResponses({0}, means, &error));
    QCOMPARE(means[0][0], 4.0);
    QVERIFY(std::isnan(means[0][2]));
    discardAndLeave(page);
  }
  void fittingTransferSelection_data() {
    QTest::addColumn<bool>("multipleProjects");
    QTest::addColumn<bool>("existingCurves");
    QTest::addColumn<bool>("cancel");
    QTest::addColumn<bool>("manualCurve");
    QTest::newRow("single-no-curves") << false << false << false << false;
    QTest::newRow("single-with-curves") << false << true << false << false;
    QTest::newRow("multiple-no-curves") << true << false << false << false;
    QTest::newRow("multiple-with-curves") << true << true << false << false;
    QTest::newRow("manual-new-curve") << true << true << false << true;
    QTest::newRow("cancel") << true << true << true << false;
  }
  void fittingTransferSelection() {
    QFETCH(bool, multipleProjects);
    QFETCH(bool, existingCurves);
    QFETCH(bool, cancel);
    QFETCH(bool, manualCurve);
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.name = doc.code = QStringLiteral("FT%1%2%3%4")
        .arg(multipleProjects).arg(existingCurves).arg(cancel).arg(manualCurve);
    if (!multipleProjects) {
      doc.subItems.resize(1);
      doc.bindings.erase(
          std::remove_if(doc.bindings.begin(), doc.bindings.end(),
                         [&](const BindingPo &b) {
                           return b.subItemId != doc.subItems[0].id;
                         }), doc.bindings.end());
    } else {
      doc.subItems[1].p1 = qint64(PeakType::PT_T1);
      // Project 2 shares curve 3 with project 3: conflicts must be resolved.
      for (auto &b : doc.bindings)
        if (b.subItemId == doc.subItems[1].id &&
            b.sampleTypeId == doc.sampleTypes[0].id)
          b.curveId = doc.curves[2].id;
    }
    if (!existingCurves) {
      doc.curves.clear();
      for (auto &b : doc.bindings)
        b.curveId = 0;
    }
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    int dialogs = 0;
    bool controlsValid = true;
    QVector<int> actualTargets;
    QVector<QVector<double>> actual;
    connect(&page, &MeasPageWgt::fittingRequested, this,
            [&](const QVector<int> &curveRows,
                const QVector<QVector<double>> &responses) {
              actualTargets = curveRows;
              actual = responses;
            });
    QTimer timer;
    connect(&timer, &QTimer::timeout, &page, [&] {
      auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!modal)
        return;
      ++dialogs;
      const auto selectors = modal->findChildren<QComboBox *>("fittingTargetCurve");
      auto *buttons = modal->findChild<QDialogButtonBox *>();
      if (selectors.size() != doc.subItems.size() || !buttons) {
        controlsValid = false;
        modal->reject();
        return;
      }
      auto *ok = buttons->button(QDialogButtonBox::Ok);
      for (auto *combo : selectors) {
        controlsValid &= combo->isEnabled() &&
                         combo->count() == doc.curves.size() + 2;
        for (int i = 0; i < doc.curves.size(); ++i)
          controlsValid &= combo->itemText(combo->findData(i)) == doc.curves[i].name;
      }
      controlsValid &= selectors[0]->currentData().toInt() == (existingCurves ? 0 : -1);
      if (multipleProjects) {
        controlsValid &= selectors[1]->currentData().toInt() == (existingCurves ? 2 : -1);
        if (existingCurves)
          controlsValid &= !ok->isEnabled(); // Shared target conflict.
        for (int i = 2; i < selectors.size(); ++i)
          selectors[i]->setCurrentIndex(selectors[i]->findData(-2));
        controlsValid &= ok->isEnabled();
        if (manualCurve)
          selectors[1]->setCurrentIndex(selectors[1]->findData(-1));
      }
      if (cancel || !ok->isEnabled())
        modal->reject();
      else
        ok->click();
    });
    timer.start(0);
    QVERIFY(QMetaObject::invokeMethod(&page, "on_commandLinkButton_clicked"));
    timer.stop();
    QCOMPARE(dialogs, multipleProjects || existingCurves ? 1 : 0);
    QVERIFY(controlsValid);
    if (cancel) {
      QVERIFY(actual.isEmpty());
      QVERIFY(session.isDirty());
    } else {
      QCOMPARE(actual.size(), multipleProjects ? 2 : 1);
      QCOMPARE(actualTargets.size(), actual.size());
      QCOMPARE(actualTargets[0], existingCurves ? 0 : -1);
      QCOMPARE(actual[0].size(), 20);
      QCOMPARE(actual[0][0], 50.0);
      QVERIFY(std::isnan(actual[0][1]));
      if (multipleProjects) {
        QCOMPARE(actualTargets[1], existingCurves && !manualCurve ? 2 : -1);
        QCOMPARE(actual[1][0], 60.0);
      }
      QVERIFY(!session.isDirty());
    }
  }
  void allProjectFormulasAndPeakSignalsAreVisible() {
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *result = page.findChild<QTableView *>("tableViewResult");
    auto *stats = page.findChild<QTableView *>("tableViewStatis");
    QVERIFY(result && stats);
    QCOMPARE(measurementModel(result)->resultColumnCount(),
             11); // 5 projects + 6 peaks
    QCOMPARE(result->model()->rowCount(), 1);
    QCOMPARE(stats->model()->rowCount(), 11);
    for (int col = 0; col < 11; ++col)
      QVERIFY(!result->isColumnHidden(resultColumn(result, col)));
    QCOMPARE(result->model()
                 ->headerData(resultColumn(result, 0), Qt::Horizontal)
                 .toString(),
             QStringLiteral("C"));
    QCOMPARE(result->model()
                 ->headerData(resultColumn(result, 1), Qt::Horizontal)
                 .toString(),
             QStringLiteral("C"));
    for (int i = 0; i < 5; ++i)
      QCOMPARE(
          result->model()->index(0, resultColumn(result, i)).data().toDouble(),
          50.0);
    for (int i = 0; i < 6; ++i) {
      const QString peak = i == 0 ? QStringLiteral("C") : QString("T%1").arg(i);
      const QString header = peak + QStringLiteral("信号");
      QCOMPARE(result->model()
                   ->headerData(resultColumn(result, i + 5), Qt::Horizontal)
                   .toString(),
               header);
      QCOMPARE(stats->model()->headerData(i + 5, Qt::Vertical).toString(),
               header);
      QCOMPARE(result->model()
                   ->index(0, resultColumn(result, i + 5))
                   .data()
                   .toDouble(),
               50.0 + i * 10);
    }
    discardAndLeave(page);
  }
  void resultColumnsFollowConfiguredProjectsAndPeaks() {
    auto &session = ItemEditSession::instance();
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *result = page.findChild<QTableView *>("tableViewResult");
    QVERIFY(result);
    QAbstractItemModelTester modelTester(
        result->model(),
        QAbstractItemModelTester::FailureReportingMode::QtTest);
    QCOMPARE(measurementModel(result)->resultColumnCount(), 11);

    auto doc = session.current();
    doc.subItems.resize(2);
    doc.peaks.resize(3);
    doc.subItems[0].formulaType = qint64(FormulaType::P1OverP2);
    doc.subItems[0].p1 = qint64(PeakType::PT_T1);
    doc.subItems[0].p2 = qint64(PeakType::PT_C);
    doc.subItems[1].formulaType = qint64(FormulaType::P1OverP2);
    doc.subItems[1].p1 = qint64(PeakType::PT_T2);
    doc.subItems[1].p2 = qint64(PeakType::PT_C);
    doc.bindings.clear();
    QVERIFY(session.replaceWorking(doc));
    page.onEnter(ETest);

    const QStringList expected{"T1/C", "T2/C", "C信号", "T1信号", "T2信号"};
    QCOMPARE(measurementModel(result)->resultColumnCount(), expected.size());
    QCOMPARE(result->model()->rowCount(), 1);
    for (int column = 0; column < expected.size(); ++column) {
      QCOMPARE(result->model()
                   ->headerData(resultColumn(result, column), Qt::Horizontal)
                   .toString(),
               expected[column]);
      QVERIFY(!result->isColumnHidden(resultColumn(result, column)));
    }
    QCOMPARE(
        result->model()->index(0, resultColumn(result, 0)).data().toDouble(),
        60.0 / 50.0);
    QCOMPARE(
        result->model()->index(0, resultColumn(result, 1)).data().toDouble(),
        70.0 / 50.0);
    QCOMPARE(
        result->model()->index(0, resultColumn(result, 2)).data().toDouble(),
        50.0);
    QCOMPARE(
        result->model()->index(0, resultColumn(result, 4)).data().toDouble(),
        70.0);
    discardAndLeave(page);
  }
  void pairedViewsShareKeyboardSelectionAndScroll() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    TemporaryIdAllocator ids(doc);
    const auto first = doc.measurements.first();
    for (int i = 0; i < 35; ++i) {
      auto record = first;
      record.id = ids.next();
      doc.measurements.append(record);
    }
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.resize(1100, 750);
    page.onEnter(ETest);
    page.show();
    auto *raw = page.findChild<QTableView *>("tableViewData");
    auto *result = page.findChild<QTableView *>("tableViewResult");
    QVERIFY(raw && result);
    QAbstractItemModelTester modelTester(
        raw->model(), QAbstractItemModelTester::FailureReportingMode::QtTest);
    QCOMPARE(raw->model(), result->model());
    QCOMPARE(raw->selectionModel(), result->selectionModel());
    const int resultCol = resultColumn(result, 0);
    QTest::qWait(20);
    QTest::mouseClick(raw->viewport(), Qt::LeftButton, Qt::NoModifier,
                      raw->visualRect(raw->model()->index(0, 0)).center());
    QTest::mouseClick(
        result->viewport(), Qt::LeftButton, Qt::ControlModifier,
        result->visualRect(result->model()->index(2, resultCol)).center());
    QCOMPARE(raw->selectionModel()->selectedRows().size(), 2);
    QCOMPARE(raw->currentIndex().row(), 2);
    QCOMPARE(result->currentIndex(), raw->currentIndex());
    QTest::keyClick(result, Qt::Key_Up, Qt::ShiftModifier);
    QCOMPARE(raw->currentIndex().row(), 1);
    QCOMPARE(result->currentIndex(), raw->currentIndex());
    QVERIFY(raw->selectionModel()->isRowSelected(1, {}));
    QVERIFY(raw->selectionModel()->isRowSelected(2, {}));
    QTest::mouseClick(raw->viewport(), Qt::LeftButton, Qt::ControlModifier,
                      raw->visualRect(raw->model()->index(2, 0)).center());
    QVERIFY(!result->selectionModel()->isRowSelected(2, {}));
    QVERIFY(result->selectionModel()->isRowSelected(1, {}));
    raw->setRowHeight(0, raw->rowHeight(0) + 15);
    QCOMPARE(result->rowHeight(0), raw->rowHeight(0));
    result->verticalScrollBar()->setValue(
        result->verticalScrollBar()->maximum());
    QTRY_COMPARE(raw->verticalScrollBar()->value(),
                 result->verticalScrollBar()->value());
    QCOMPARE(raw->rowAt(0), result->rowAt(0));
    QCOMPARE(raw->rowViewportPosition(raw->rowAt(0)),
             result->rowViewportPosition(result->rowAt(0)));
    discardAndLeave(page);
  }
  void emptyPageCanLoadAnItemAndAcquireAgain() {
    auto &session = ItemEditSession::instance();
    session.clear();
    MeasPageWgt page;
    page.onEnter(ETest);
    QVERIFY(!page.isEnabled());
    QVERIFY(session.create(fixture()));
    page.onEnter(ETest);
    QVERIFY(page.isEnabled());
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    auto *data = page.findChild<QTableView *>("tableViewData");
    QVERIFY(solutions && data);
    solutions->setCurrentRow(1);
    const int previous = data->model()->rowCount();
    DeviceServer::instance().signalAcqReceivedFromDevice(signal(), 600, false,
                                                         {});
    QCOMPARE(data->model()->rowCount(), previous + 1);
    discardAndLeave(page);
  }
  void savedRowKeysRemainUniqueWhenTemporaryIdsAreReused() {
    auto &session = ItemEditSession::instance();
    auto document = session.current();
    document.name = document.code = "unique-row-keys";
    QVERIFY(session.replaceWorking(document));
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    auto *data = page.findChild<QTableView *>("tableViewData");
    QVERIFY(solutions && data);
    solutions->setCurrentRow(1);
    DeviceServer::instance().signalAcqReceivedFromDevice(signal(), 600, false,
                                                         {});
    auto *model = measurementModel(data);
    QAbstractItemModelTester modelTester(
        model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    const int savedRow = model->rowCount() - 1;
    const auto key = model->rowKey(savedRow);
    data->selectRow(savedRow);
    QString error;
    QVERIFY2(session.commit(&error), qPrintable(error));
    QCOMPARE(model->rowKey(savedRow), key);
    QVERIFY(model->recordId(savedRow) > 0);
    DeviceServer::instance().signalAcqReceivedFromDevice(signal(), 600, false,
                                                         {});
    QCOMPARE(model->rowKey(savedRow), key);
    QVERIFY(model->rowKey(model->rowCount() - 1) != key);
    QVERIFY(model->recordId(model->rowCount() - 1) < 0);
    QCOMPARE(data->selectionModel()->selectedRows().size(), 1);
    QCOMPARE(data->selectionModel()->selectedRows().first().row(), savedRow);
    discardAndLeave(page);
  }
  void csvUsesSameColumnsAndOmitsConcentrationsAndConclusions() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.subItems[0].formulaType = qint64(FormulaType::P1OverP2);
    doc.subItems[0].p1 = qint64(PeakType::PT_T1);
    doc.subItems[0].p2 = qint64(PeakType::PT_C);
    doc.subItems[1].formulaType = qint64(FormulaType::P1OverP2);
    doc.subItems[1].p1 = qint64(PeakType::PT_T2);
    doc.subItems[1].p2 = qint64(PeakType::PT_C);
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    QString error;
    const auto path = directory.filePath("measure.csv");
    QVERIFY2(page.exportData(path, &error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto csv = QString::fromUtf8(file.readAll());
    QVERIFY(csv.contains(QString::fromUtf8("全血 (溶液1)")));
    QVERIFY(csv.contains(QString::fromUtf8("血清 (溶液2)")));
    QVERIFY(csv.contains(QStringLiteral("\"T1/C\"")));
    QVERIFY(csv.contains(QStringLiteral("\"T2/C\"")));
    QVERIFY(!csv.contains(QStringLiteral("a,\"b")));
    QVERIFY(csv.contains(QStringLiteral("\"C信号\"")));
    QVERIFY(csv.contains(QStringLiteral("\"T5信号\"")));
    QVERIFY(csv.contains(QString::fromUtf8("统计结果")));
    QVERIFY(!csv.contains(QString::fromUtf8("结论")));
    QVERIFY(!csv.contains(QString::fromUtf8("浓度")));
    QVERIFY(!csv.contains(QString::fromUtf8("原始峰高")));
    discardAndLeave(page);
  }
  void signalResultsDoNotRequireCurveBindings() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.bindings.clear();
    doc.curves.clear();
    doc.rangeProfiles.clear();
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *result = page.findChild<QTableView *>("tableViewResult");
    QVERIFY(result);
    QCOMPARE(result->model()->rowCount(), 1);
    QCOMPARE(measurementModel(result)->resultColumnCount(), 11);
    QCOMPARE(
        result->model()->index(0, resultColumn(result, 0)).data().toDouble(),
        50.0);
    QCOMPARE(
        result->model()->index(0, resultColumn(result, 5)).data().toDouble(),
        50.0);
    discardAndLeave(page);
  }

  void sampleRecordBelongsToSampleAndDiscardKeepsStoredWaveform() {
    auto &session = ItemEditSession::instance();
    QString error;
    QVERIFY2(session.commit(&error), qPrintable(error));
    const auto saved = session.current();
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    QVERIFY(solutions);
    solutions->setCurrentRow(1);
    QVERIFY(QMetaObject::invokeMethod(
        &page, "onSignalAcqReceived", Qt::DirectConnection,
        Q_ARG(QByteArray, signal()), Q_ARG(uint32_t, uint32_t(600)),
        Q_ARG(bool, false), Q_ARG(QString, QString())));
    QCOMPARE(session.current().measurements.size(),
             saved.measurements.size() + 1);
    const auto fresh = session.current().measurements.last();
    QVERIFY(fresh.id < 0);
    QCOMPARE(fresh.sampleTypeId, saved.sampleTypes.first().id);
    QCOMPARE(fresh.solutionIndex, 0);
    QCOMPARE(fresh.newPayload, QByteArray(4, 0) + signal());
    page.giveUp();
    QVERIFY(session.current() == saved);
    QByteArray payload;
    QVERIFY(ItemRepository::instance().readWaveform(saved.measurements[0].id,
                                                    payload, &error));
    QCOMPARE(payload, QByteArray(4, 0) + signal());
    solutions->setCurrentRow(1);
    // A subsequent sample saves and reloads using repository metadata plus lazy
    // BLOB.
    QVERIFY(QMetaObject::invokeMethod(
        &page, "onSignalAcqReceived", Qt::DirectConnection,
        Q_ARG(QByteArray, signal()), Q_ARG(uint32_t, uint32_t(600)),
        Q_ARG(bool, false), Q_ARG(QString, QString())));
    QVERIFY2(session.commit(&error), qPrintable(error));
    ItemPo reloaded;
    QVERIFY(ItemRepository::instance().load(saved.id, reloaded, &error));
    QCOMPARE(reloaded.measurements.size(), saved.measurements.size() + 1);
    QVERIFY(ItemRepository::instance().readWaveform(
        reloaded.measurements.last().id, payload, &error));
    QCOMPARE(payload, QByteArray(4, 0) + signal());
    discardAndLeave(page);
  }
  void cancelledLeaveRestoresSamplingWithoutResettingSelection() {
    auto &session = ItemEditSession::instance();
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *samples = page.findChild<QListWidget *>("listSampType");
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    QVERIFY(samples);
    QVERIFY(solutions);
    samples->setCurrentRow(1);
    solutions->setCurrentRow(3);
    const auto count = session.current().measurements.size();
    QStringList observed;
    {
      // A frame already queued before disconnect must also be rejected while
      // the modal leave question is processing events.
      QTimer::singleShot(0, [&page] {
        QMetaObject::invokeMethod(
            &page, "onSignalAcqReceived", Qt::DirectConnection,
            Q_ARG(QByteArray, signal()), Q_ARG(uint32_t, uint32_t(600)),
            Q_ARG(bool, false), Q_ARG(QString, QString()));
      });
      auto answers = answerPrompts({QMessageBox::Cancel}, observed);
      QVERIFY(!page.onLeave(EHome));
    }
    QCOMPARE(observed.size(), 1);
    QCOMPARE(session.current().measurements.size(), count);
    QCOMPARE(samples->currentRow(), 1);
    QCOMPARE(solutions->currentRow(), 3);
    DeviceServer::instance().signalAcqReceivedFromDevice(signal(), 600, false,
                                                         {});
    QCOMPARE(session.current().measurements.size(), count + 1);
    QCOMPARE(session.current().measurements.last().sampleTypeId,
             session.current().sampleTypes[1].id);
    QCOMPARE(session.current().measurements.last().solutionIndex, 2);
    discardAndLeave(page);
  }
  void successfulMeasurementLeaveRejectsLateFrames() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.name = doc.code = "LateFrame";
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    QVERIFY(solutions);
    solutions->setCurrentRow(1);
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Save}, observed);
      QVERIFY(page.onLeave(EItem));
    }
    QCOMPARE(observed.size(), 1);
    QVERIFY(!session.isDirty());
    const auto count = session.current().measurements.size();
    QVERIFY(QMetaObject::invokeMethod(
        &page, "onSignalAcqReceived", Qt::DirectConnection,
        Q_ARG(QByteArray, signal()), Q_ARG(uint32_t, uint32_t(600)),
        Q_ARG(bool, false), Q_ARG(QString, QString())));
    DeviceServer::instance().signalAcqReceivedFromDevice(signal(), 600, false,
                                                         {});
    QCOMPARE(session.current().measurements.size(), count);
  }
  void failedMeasurementLeaveSaveRestoresSamplingAndSelection() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.name = doc.code = "MeasFail";
    QVERIFY(session.replaceWorking(doc));
    QString error;
    QVERIFY2(session.commit(&error), qPrintable(error));
    auto other = fixture();
    other.name = "OtherMeas";
    other.code = "Duplicate";
    SaveResult saved;
    QVERIFY2(ItemRepository::instance().save({}, other, saved, &error),
             qPrintable(error));
    doc = session.current();
    doc.code = other.code;
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *samples = page.findChild<QListWidget *>("listSampType");
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    QVERIFY(samples && solutions);
    samples->setCurrentRow(1);
    solutions->setCurrentRow(4);
    QStringList observed;
    {
      auto answers =
          answerPrompts({QMessageBox::Save, QMessageBox::Ok}, observed);
      QVERIFY(!page.onLeave(EItem));
    }
    QCOMPARE(observed.size(), 2);
    QVERIFY(session.isDirty());
    QCOMPARE(samples->currentRow(), 1);
    QCOMPARE(solutions->currentRow(), 4);
    const auto count = session.current().measurements.size();
    DeviceServer::instance().signalAcqReceivedFromDevice(signal(), 600, false,
                                                         {});
    QCOMPARE(session.current().measurements.size(), count + 1);
    QCOMPARE(session.current().measurements.last().solutionIndex, 3);
    discardAndLeave(page);
  }
  void cancelledCardLeaveStopsContinuousIo_data() {
    QTest::addColumn<bool>("writing");
    QTest::newRow("continuous-read") << false;
    QTest::newRow("continuous-write") << true;
  }
  void cancelledCardLeaveStopsContinuousIo() {
    QFETCH(bool, writing);
    if (FLUORCALIBTOOL_LITE) QSKIP("Card reader controls are unavailable in the lite edition.");
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.name = doc.code = writing ? "CardLoopW" : "CardLoopR";
    QVERIFY(session.replaceWorking(doc));
    CardPageWgt page;
    page.onEnter(EGenerate);
    auto *serial = page.findChild<QPushButton *>("btnOpenSerial");
    auto *read = page.findChild<QPushButton *>("btnReadCard");
    auto *write = page.findChild<QPushButton *>("btnWriteCard");
    auto *timer = page.findChild<QTimer *>();
    auto *messages = page.findChild<QTextBrowser *>("textBrowser");
    QVERIFY(serial && read && write && timer && messages);
    // Exercise the page's open-port controls without a physical card reader.
    serial->setText(QString::fromUtf8("关闭"));
    read->setEnabled(true);
    write->setEnabled(true);
    const char *toggle =
        writing ? "on_btnWriteCard_clicked" : "on_btnReadCard_clicked";
    QVERIFY(QMetaObject::invokeMethod(&page, toggle));
    QVERIFY(timer->isActive());
    QVERIFY(!serial->isEnabled());
    QVERIFY(page.save());
    QVERIFY(!session.isDirty());
    QVERIFY(timer->isActive());
    QVERIFY(!serial->isEnabled());
    doc = session.current();
    ++doc.serialNumber;
    QVERIFY(session.replaceWorking(doc));
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Cancel}, observed);
      QVERIFY(!page.onLeave(EItem));
    }
    QCOMPARE(observed.size(), 1);
    QCOMPARE(serial->text(), QString::fromUtf8("关闭"));
    QVERIFY(serial->isEnabled());
    QVERIFY(read->isEnabled());
    QVERIFY(write->isEnabled());
    QCOMPARE(read->text(), QString::fromUtf8("开始连续验卡"));
    QCOMPARE(write->text(), QString::fromUtf8("开始连续写卡"));
    QVERIFY(!timer->isActive());
    const auto before = session.current();
    const auto log = messages->toPlainText();
    emit CardReader::instance().errorStatus(CardReader::ES_CheckErr);
    emit CardReader::instance().cardStatus(HXW523::ECS_Success);
    emit CardReader::instance().readReady("late invalid card data");
    QCOMPARE(messages->toPlainText(), log);
    QVERIFY(session.current() == before);
    QVERIFY(!timer->isActive());
    // Continuing editing requires an explicit user restart of the card loop.
    QVERIFY(QMetaObject::invokeMethod(&page, toggle));
    QVERIFY(timer->isActive());
    discardAndLeave(page);
    QVERIFY(!timer->isActive());
  }
  void cardSerialNumberChangesCanBeSavedAndDiscarded() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.name = doc.code = "CardDirty";
    QVERIFY(session.replaceWorking(doc));
    QString error;
    QVERIFY2(session.commit(&error), qPrintable(error));
    const auto original = session.current().serialNumber;
    CardPageWgt page;
    page.onEnter(EGenerate);
    auto *serial = page.findChild<QSpinBox *>("sbxSerial");
    auto *category = page.findChild<QComboBox *>("cbbQrType");
    QVERIFY(serial && category);
    doc = session.current();
    ++doc.serialNumber;
    QVERIFY(session.replaceWorking(doc));
    QStringList observed;
    {
      auto answers = answerPrompts({QMessageBox::Save}, observed);
      QVERIFY(page.onLeave(EItem));
    }
    QCOMPARE(observed.size(), 1);
    QVERIFY(!session.isDirty());
    QCOMPARE(session.current().serialNumber, original + 1);
    doc = session.current();
    ++doc.serialNumber;
    QVERIFY(session.replaceWorking(doc));
    page.onEnter(EGenerate);
    category->setCurrentIndex(1);
    {
      auto answers = answerPrompts({QMessageBox::Cancel}, observed);
      QVERIFY(!page.onLeave(EItem));
    }
    QCOMPARE(serial->value(), int(original + 2));
    QCOMPARE(category->currentIndex(), 1);
    page.giveUp();
    QVERIFY(!session.isDirty());
    QCOMPARE(session.current().serialNumber, original + 1);
    QCOMPARE(serial->value(), int(original + 1));
    QCOMPARE(category->currentIndex(), 0);

    doc = session.current();
    ++doc.serialNumber;
    QVERIFY(session.replaceWorking(doc));
    category->setCurrentIndex(1);
    discardAndLeave(page);
    QVERIFY(!session.isDirty());
    QCOMPARE(session.current().serialNumber, original + 1);
    QCOMPARE(category->currentIndex(), 1);
  }
  void noDetectionItemRejectsSampleWithoutAllocatingRecord() {
    auto &session = ItemEditSession::instance();
    auto doc = session.current();
    doc.subItems.clear();
    doc.bindings.clear();
    doc.measurements.clear();
    QVERIFY(session.replaceWorking(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    QVERIFY(solutions);
    solutions->setCurrentRow(1);
    QTimer::singleShot(0, [] {
      for (auto *widget : QApplication::topLevelWidgets())
        if (auto *box = qobject_cast<QMessageBox *>(widget))
          box->accept();
    });
    QSignalSpy acquisition(&DeviceServer::instance(),
                           &DeviceServer::acquisitionStateChanged);
    QVERIFY(QMetaObject::invokeMethod(
        &page, "onSignalAcqReceived", Qt::DirectConnection,
        Q_ARG(QByteArray, signal()), Q_ARG(uint32_t, uint32_t(600)),
        Q_ARG(bool, false), Q_ARG(QString, QString())));
    QVERIFY(session.current().measurements.isEmpty());
    QVERIFY(!DeviceServer::instance().isAcquiring());
    QCOMPARE(acquisition.count(), 0);
    discardAndLeave(page);
  }
  void qrPreviewKeeps300PixelsAndMessagesShrinkFirst() {
    CardPageWgt page;
    page.resize(1200, 850);
    page.onEnter(EGenerate);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));

    auto *preview = page.findChild<QLabel *>("lblCode");
    auto *card = page.findChild<QGroupBox *>("groupBoxCard");
    auto *messages = page.findChild<QGroupBox *>("groupBoxCode_2");
    auto *qrArea = page.findChild<QGroupBox *>("groupBoxCode");
    auto *right = page.findChild<QGroupBox *>("groupBox");
    QVERIFY(preview && card && messages && qrArea && right);
    if (FLUORCALIBTOOL_LITE) {
      QVERIFY(card->isHidden() && right->isHidden());
      QVERIFY(qrArea->isVisible() && messages->isVisible());
      QCOMPARE(preview->size(), QSize(300, 300));
      QVERIFY(!preview->pixmap(Qt::ReturnByValue).isNull());
      QVERIFY(messages->width() > qrArea->width());
      auto *timer = page.findChild<QTimer *>();
      QVERIFY(timer && !timer->isActive());
      QVERIFY(QMetaObject::invokeMethod(&page, "on_btnWriteCard_clicked"));
      QVERIFY(!timer->isActive());
      const auto saved = directory.filePath("lite-qrcode-group");
      QVERIFY(QDir().mkpath(saved));
      QString error;
      QVERIFY2(page.exportQrGroup(saved, false, &error), qPrintable(error));
      discardAndLeave(page);
      return;
    }
    QCOMPARE(card->sizePolicy().verticalPolicy(), QSizePolicy::Fixed);
    QVERIFY2(card->height() <= card->sizeHint().height() + 8,
             "Card reader controls should not be separated by extra vertical "
             "space.");
    // The left column should only be slightly wider than the 300px QR.
    // All extra horizontal space belongs to the right preview.
    auto *layout = page.findChild<QGridLayout *>("gridLayout_2");
    QVERIFY(layout);
    QCOMPARE(layout->columnStretch(0), 0);
    QCOMPARE(layout->columnStretch(1), 1);
    QCOMPARE(layout->columnMinimumWidth(0), 360);
    QCOMPARE(qrArea->maximumWidth(), 380);
    QCOMPARE(card->maximumWidth(), 380);
    QCOMPARE(messages->maximumWidth(), 380);
    QCOMPARE(layout->rowStretch(0), 0);
    QCOMPARE(layout->rowStretch(1), 0);
    QCOMPARE(layout->rowStretch(2), 1);
    QCOMPARE(preview->sizePolicy().horizontalPolicy(), QSizePolicy::Preferred);
    QCOMPARE(qrArea->sizePolicy().horizontalPolicy(), QSizePolicy::Preferred);
    QCOMPARE(messages->sizePolicy().horizontalPolicy(), QSizePolicy::Preferred);
    QCOMPARE(preview->size(), QSize(300, 300));
    QCOMPARE(preview->minimumSize(), QSize(300, 300));
    QCOMPARE(preview->maximumSize(), QSize(300, 300));
    const auto pixmap = preview->pixmap(Qt::ReturnByValue);
    QVERIFY(!pixmap.isNull());
    QCOMPARE(pixmap.size(), QSize(300, 300));

    const int messageHeight = messages->height();
    const int cardHeight = card->height();
    const int qrWidth = qrArea->width();
    const int rightWidth = right->width();
    QVERIFY2(qrWidth >= 350 && qrWidth <= 380,
             "The left panel should be about 360px wide.");
    QVERIFY(rightWidth > qrWidth);
    QCOMPARE(layout->columnMinimumWidth(0), 360);
    page.resize(page.width(), page.height() - 110);
    QTRY_VERIFY2(messages->height() < messageHeight,
                 "System messages should shrink before the QR preview.");
    QCOMPARE(preview->size(), QSize(300, 300));
    QCOMPARE(preview->pixmap(Qt::ReturnByValue).size(), QSize(300, 300));
    QVERIFY(qrArea->width() >= 350 && qrArea->width() <= 380);
    QVERIFY(right->width() > qrArea->width());
    QCOMPARE(card->height(), cardHeight);

    const int compactRightWidth = right->width();
    page.resize(page.width() + 200, page.height());
    QTRY_VERIFY2(right->width() >= compactRightWidth + 150,
                 "Extra horizontal space should expand the data preview.");
    QVERIFY(qrArea->width() >= 350 && qrArea->width() <= 380);
    QCOMPARE(preview->size(), QSize(300, 300));
    QCOMPARE(preview->pixmap(Qt::ReturnByValue).size(), QSize(300, 300));

    // Generated image files must still contain full-resolution QR codes.
    const auto saved = directory.filePath("fixed-qrcode-group");
    QVERIFY(QDir().mkpath(saved));
    QString error;
    QVERIFY2(page.exportQrGroup(saved, false, &error), qPrintable(error));
    QVERIFY(QFileInfo::exists(
        QDir(saved).filePath(QString::fromUtf8("Identification-B-Measure.png"))));
    discardAndLeave(page);
  }
  void qrExportReportsOnlyTheShortInputError() {
    auto &session = ItemEditSession::instance();
    auto document = session.current();
    document.name = QString(31, QChar(0x4e00));
    QVERIFY(session.replaceWorking(document));
    CardPageWgt page;
    page.onEnter(EGenerate);
    QTemporaryDir output;
    QString error;
    QVERIFY(!page.exportQrGroup(output.path(), false, &error));
    QCOMPARE(error, QString::fromUtf8("项目名称超出1个字符。"));
    QCOMPARE(QDir(output.path()).entryList(QDir::Files).size(), 0);
  }
  void qrPreviewDoesNotWriteToWorkingDirectory_data() {
    QTest::addColumn<int>("mode");
    QTest::addColumn<int>("existingOutput");
    for (int mode : {0, 1}) {
      const QByteArray prefix = mode == 0 ? "info-" : "item-";
      QTest::newRow((prefix + "no-file").constData()) << mode << 0;
      QTest::newRow((prefix + "directory").constData()) << mode << 1;
      QTest::newRow((prefix + "existing-file").constData()) << mode << 2;
    }
  }
  void qrPreviewDoesNotWriteToWorkingDirectory() {
    QFETCH(int, mode);
    QFETCH(int, existingOutput);
    QTemporaryDir working;
    QVERIFY(working.isValid());
    const auto path = working.filePath("out.png");
    if (existingOutput == 1)
      QVERIFY(QDir().mkdir(path));
    else if (existingOutput == 2) {
      QFile existing(path);
      QVERIFY(existing.open(QIODevice::WriteOnly));
      QCOMPARE(existing.write("keep-existing-file"), qint64(18));
    }
    CardPageWgt page;
    page.onEnter(EGenerate);
    auto *device = page.findChild<QComboBox *>("cbbQrType");
    auto *preview = page.findChild<QLabel *>("lblCode");
    QVERIFY(device && preview);
    QCOMPARE(device->count(), 2);
    QCOMPARE(device->currentText(), QString::fromUtf8("标识码"));
    QVERIFY(!preview->pixmap(Qt::ReturnByValue).isNull());
    const auto infoCode = preview->pixmap(Qt::ReturnByValue).cacheKey();
    // Selecting a different QR category generates the new QR immediately.
    device->setCurrentIndex(1);
    QVERIFY(!preview->pixmap(Qt::ReturnByValue).isNull());
    QVERIFY(preview->pixmap(Qt::ReturnByValue).cacheKey() != infoCode);
    device->setCurrentIndex(mode);
    const auto original = QDir::currentPath();
    const auto restoreDirectory =
        qScopeGuard([original] { QDir::setCurrent(original); });
    QVERIFY(QDir::setCurrent(working.path()));
    QStringList warnings;
    QTimer dialogs;
    connect(&dialogs, &QTimer::timeout, &page, [&] {
      if (auto *box =
              qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
        warnings.append(box->text());
        box->accept();
      }
    });
    dialogs.start(0);
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    QVERIFY(!preview->pixmap(Qt::ReturnByValue).isNull());
    if (existingOutput == 0)
      QVERIFY(!QFileInfo::exists(path));
    else if (existingOutput == 1)
      QVERIFY(QFileInfo(path).isDir());
    else {
      QFile existing(path);
      QVERIFY(existing.open(QIODevice::ReadOnly));
      QCOMPARE(existing.readAll(), QByteArray("keep-existing-file"));
    }
    dialogs.stop();
    discardAndLeave(page);
  }
  void qrGroupExportCreatesBothNamedCodes_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("fileName");
    QTest::newRow("plain") << QString("Measure") << QString("Measure");
    QTest::newRow("slash") << QString("Measure/Ratio")
                           << QString("Measure_Ratio");
  }
  void qrGroupExportCreatesBothNamedCodes() {
    QFETCH(QString, name);
    QFETCH(QString, fileName);
    auto &session = ItemEditSession::instance();
    auto document = session.current();
    document.name = name;
    document.curves[0].name = QStringLiteral("第一条曲线");
    document.curves[0].points = {{0, 0}, {}, {2.5, 5.25}};
    document.rangeProfiles[0].name = QStringLiteral("成人参考范围");
    QVERIFY(session.replaceWorking(document));
    CardPageWgt page;
    page.onEnter(EGenerate);
    auto *category = page.findChild<QComboBox *>("cbbQrType");
    auto *image = page.findChild<QLabel *>("lblCode");
    auto *projectName = page.findChild<QLineEdit *>("letName");
    QVERIFY(category && image && projectName);
    QCOMPARE(projectName->text(), name);
    QCOMPARE(category->itemText(0), QString::fromUtf8("标识码"));
    QCOMPARE(category->itemText(1), QString::fromUtf8("标曲码"));

    category->setCurrentIndex(
        1); // The selected preview need not be the first QR.
    const auto previewKey = image->pixmap(Qt::ReturnByValue).cacheKey();
    QTemporaryDir output;
    QVERIFY(output.isValid());
    QString error;
    QVERIFY2(page.exportQrGroup(output.path(), false, &error),
             qPrintable(error));
    QCOMPARE(category->currentIndex(), 1);
    QCOMPARE(image->pixmap(Qt::ReturnByValue).cacheKey(), previewKey);

    const auto identityFile =
        output.filePath(QString::fromUtf8("Identification-B-%1.png").arg(fileName));
    const auto calibrationFile =
        output.filePath(QString::fromUtf8("reagents-with-info-B-%1.png").arg(fileName));
    QVERIFY(QFileInfo::exists(identityFile));
    QVERIFY(QFileInfo::exists(calibrationFile));
    QCOMPARE(QDir(output.path()).entryList({"*.png"}, QDir::Files).size(), 2);
    std::string qrError;
    const QImage rawIdentity = QrCodeSrv::generateQrCode("M B", qrError);
    QVERIFY2(!rawIdentity.isNull(), qrError.c_str());
    const QImage identityImage(identityFile);
    QCOMPARE(identityImage.convertToFormat(QImage::Format_Grayscale8),
             rawIdentity.convertToFormat(QImage::Format_Grayscale8));
    const QImage label(calibrationFile);
    QCOMPARE(label.size(), QSize(1890, 945));
    QCOMPARE(label.dotsPerMeterX(), 23622);
    QCOMPARE(label.dotsPerMeterY(), 23622);
    QVERIFY(hasDarkLabelText(label));

    const auto identity = QrCodeSrv::decodeQrImageFile(identityFile, &error);
    QVERIFY2(identity.has_value(), qPrintable(error));
    QCOMPARE(*identity, std::string("M B"));

    QByteArray originalPackage;
    QVERIFY2(ItemPackageCodec::encodeQr(ItemEditSession::instance().current(),
                                        originalPackage, &error),
             qPrintable(error));
    const auto calibration =
        QrCodeSrv::decodeQrImageFile(calibrationFile, &error);
    QVERIFY2(calibration.has_value(), qPrintable(error));
    QCOMPARE(QByteArray::fromStdString(*calibration), originalPackage);
    ItemPo decoded;
    QVERIFY2(ItemPackageCodec::decodeQr(QByteArray::fromStdString(*calibration),
                                        decoded, &error),
             qPrintable(error));
    QCOMPARE(decoded.name, name);
    QCOMPARE(decoded.curves[0].name, document.curves[0].name);
    QVERIFY(decoded.curves[0].points == document.curves[0].points);
    QCOMPARE(decoded.rangeProfiles[0].name, document.rangeProfiles[0].name);
    QCOMPARE(session.current().name, name);
    discardAndLeave(page);
  }
  void oversizedCalibrationQrWarnsAndReagentFileKeepsDetails() {
    auto &session = ItemEditSession::instance();
    auto document = session.current();
    // Distinct measurements keep the compressed full payload above 2 KB.
    QRandomGenerator random(12345);
    for (auto &curve : document.curves)
      for (int i = 0; i < 20; ++i)
        curve.points.append(
            {i + random.generateDouble(), i + random.generateDouble()});
    QVERIFY(session.replaceWorking(document));
    QTemporaryDir output;
    QVERIFY(output.isValid());
    CardPageWgt page;
    QStringList warnings;
    bool exportDialogOpened = false;
    QTimer dialogs;
    connect(&dialogs, &QTimer::timeout, &page, [&] {
      auto *active = QApplication::activeModalWidget();
      if (auto *box = qobject_cast<QMessageBox *>(active)) {
        warnings.append(box->text());
        box->accept();
      } else if (auto *preview = qobject_cast<QrExportDlg *>(active)) {
        exportDialogOpened = true;
        preview->reject();
      } else if (auto *picker = qobject_cast<QFileDialog *>(active)) {
        picker->setDirectory(output.path());
        QMetaObject::invokeMethod(picker, "accept", Qt::DirectConnection);
      }
    });
    dialogs.start(0);
    page.onEnter(EGenerate);
    QVERIFY(warnings.isEmpty()); // Identification codes have no calibration data.
    auto *category = page.findChild<QComboBox *>("cbbQrType");
    QVERIFY(category);
    category->setCurrentIndex(1);
    QCOMPARE(warnings.size(), 1);
    for (const auto *term : {"2 KB", "拟合点", "曲线名称", "参考范围名称", "试剂文件"})
      QVERIFY(warnings.first().contains(QString::fromUtf8(term)));
    page.on_btnSaveQRGroup_clicked();
    QVERIFY(exportDialogOpened);
    QCOMPARE(warnings.size(), 2);
    QString error;
    QVERIFY2(page.exportQrGroup(output.path(), false, &error), qPrintable(error));
    QCOMPARE(warnings.size(), 3);
    const auto payload = QrCodeSrv::decodeQrImageFile(
        output.filePath(QrExportDlg::fileNames(document).at(2)), &error);
    QVERIFY2(payload.has_value(), qPrintable(error));
    ItemPo compact;
    QVERIFY2(ItemPackageCodec::decodeQr(QByteArray::fromStdString(*payload),
                                        compact, &error), qPrintable(error));
    QVERIFY(compact.curves.first().points.isEmpty());
    QVERIFY(compact.curves.first().name != document.curves.first().name);
    QVERIFY(compact.rangeProfiles.first().name !=
            document.rangeProfiles.first().name);

    page.on_btnExportReagent_clicked();
    dialogs.stop();
    QCOMPARE(warnings.size(), 3);
    QFile file(output.filePath("FluorReagent"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(file.size() > 2048);
    ItemPo full;
    QVERIFY2(ItemPackageCodec::decodeReagentFile(file.readAll(), full, &error),
             qPrintable(error));
    QCOMPARE(full.curves.size(), document.curves.size());
    for (int i = 0; i < full.curves.size(); ++i) {
      QCOMPARE(full.curves[i].name, document.curves[i].name);
      QVERIFY(full.curves[i].points == document.curves[i].points);
    }
    QCOMPARE(full.rangeProfiles.first().name,
             document.rangeProfiles.first().name);
    discardAndLeave(page);
  }
  void qrGroupExportRequiresExplicitOverwrite_data() {
    qrGroupExportCreatesBothNamedCodes_data();
  }
  void qrGroupExportRequiresExplicitOverwrite() {
    QFETCH(QString, name);
    QFETCH(QString, fileName);
    auto &session = ItemEditSession::instance();
    auto document = session.current();
    document.name = fileName;
    QVERIFY(session.replaceWorking(document));
    CardPageWgt page;
    page.onEnter(EGenerate);
    QTemporaryDir output;
    QVERIFY(output.isValid());
    QString error;
    QVERIFY2(page.exportQrGroup(output.path(), false, &error),
             qPrintable(error));

    const auto identityFile =
        output.filePath(QString::fromUtf8("Identification-B-%1.png").arg(fileName));
    const auto calibrationFile =
        output.filePath(QString::fromUtf8("reagents-with-info-B-%1.png").arg(fileName));
    QFile existing(identityFile);
    QVERIFY(existing.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(existing.write("keep-original"), qint64(13));
    existing.close();

    // A slash name also collides with the corresponding literal underscore.
    document.name = name;
    QVERIFY(session.replaceWorking(document));
    QVERIFY(!page.exportQrGroup(output.path(), false, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(existing.open(QIODevice::ReadOnly));
    QCOMPARE(existing.readAll(), QByteArray("keep-original"));
    existing.close();
    QVERIFY(QFileInfo::exists(calibrationFile));

    // Explicitly allowing replacement restores both valid QR images.
    QVERIFY2(page.exportQrGroup(output.path(), true, &error),
             qPrintable(error));
    const auto identity = QrCodeSrv::decodeQrImageFile(identityFile, &error);
    QVERIFY2(identity.has_value(), qPrintable(error));
    QCOMPARE(*identity, std::string("M B"));
    const auto calibration =
        QrCodeSrv::decodeQrImageFile(calibrationFile, &error);
    QVERIFY2(calibration.has_value(), qPrintable(error));
    ItemPo decoded;
    QVERIFY2(ItemPackageCodec::decodeQr(QByteArray::fromStdString(*calibration),
                                        decoded, &error),
             qPrintable(error));
    QCOMPARE(decoded.name, name);
    discardAndLeave(page);
  }
  void qrGroupExportRejectsInvalidFileNameParts_data() {
    QTest::addColumn<bool>("batch");
    QTest::addColumn<QString>("value");
    QTest::newRow("batch-slash") << true << QString("B/1");
    QTest::newRow("name-backslash") << false << QString("Measure\\Ratio");
    QTest::newRow("name-colon") << false << QString("Measure:Ratio");
    QTest::newRow("name-trailing-period") << false << QString("Measure.");
  }
  void qrGroupExportRejectsInvalidFileNameParts() {
    QFETCH(bool, batch);
    QFETCH(QString, value);
    auto &session = ItemEditSession::instance();
    auto document = session.current();
    (batch ? document.batchNumber : document.name) = value;
    QVERIFY(session.replaceWorking(document));
    CardPageWgt page;
    page.onEnter(EGenerate);
    QTemporaryDir output;
    QVERIFY(output.isValid());
    QString error;
    QVERIFY(!page.exportQrGroup(output.path(), false, &error));
    QCOMPARE(error, QString::fromUtf8(
                        "试剂批号或项目名称不能用于文件名，请修改后重试。"));
    QVERIFY(QDir(output.path()).entryList(QDir::Files).isEmpty());
  }
  void qrExportDialogSavesThreeImages() {
    const bool usedNative =
        !QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
    const auto restoreDialogs = qScopeGuard([usedNative] {
      QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, !usedNative);
    });
    const auto originalPalette = QApplication::palette();
    const auto restorePalette = qScopeGuard([originalPalette] {
      QApplication::setPalette(originalPalette);
    });
    auto darkPalette = originalPalette;
    darkPalette.setColor(QPalette::Base, Qt::black);
    darkPalette.setColor(QPalette::Text, Qt::white);
    QApplication::setPalette(darkPalette);

    const auto &item = ItemEditSession::instance().current();
    QByteArray payload;
    QString error;
    QVERIFY2(ItemPackageCodec::encodeQr(item, payload, &error), qPrintable(error));
    std::string qrError;
    const QImage identity = QrCodeSrv::generateQrCode(
        QString("%1 %2").arg(item.code, item.batchNumber).toStdString(), qrError);
    const QImage calibration = QrCodeSrv::generateQrCode(payload.toStdString(), qrError);
    QVERIFY(!identity.isNull() && !calibration.isNull());

    QrExportDlg dialog(item, identity, calibration);
    auto *edit = dialog.findChild<QPlainTextEdit *>("editLabelText");
    auto *identityPreview = dialog.findChild<QLabel *>("lblIdentification");
    auto *calibrationPreview = dialog.findChild<QLabel *>("lblCalibration");
    auto *infoPreview = dialog.findChild<QLabel *>("lblCalibrationWithInfo");
    auto *saveIdentity = dialog.findChild<QPushButton *>("btnSaveIdentification");
    auto *saveCalibration = dialog.findChild<QPushButton *>("btnSaveCalibration");
    auto *saveInfo = dialog.findChild<QPushButton *>("btnSaveCalibrationWithInfo");
    QVERIFY(edit && identityPreview && calibrationPreview && infoPreview &&
            saveIdentity && saveCalibration && saveInfo);
    QCOMPARE(saveIdentity->text(), QString::fromUtf8("保存标识码"));
    QCOMPARE(saveCalibration->text(), QString::fromUtf8("保存标曲码"));
    QCOMPARE(saveInfo->text(), QString::fromUtf8("保存带信息标曲码"));
    QVERIFY(!dialog.findChild<QPushButton *>("btnSaveBoth"));
    const auto identityKey = identityPreview->pixmap(Qt::ReturnByValue).cacheKey();
    const auto calibrationKey = calibrationPreview->pixmap(Qt::ReturnByValue).cacheKey();
    const auto infoKey = infoPreview->pixmap(Qt::ReturnByValue).cacheKey();
    QVERIFY(hasDarkLabelText(infoPreview->pixmap(Qt::ReturnByValue).toImage()));

    edit->setPlainText(QString("Too long\n").repeated(30));
    QVERIFY(saveIdentity->isEnabled() && saveCalibration->isEnabled());
    QVERIFY(!saveInfo->isEnabled());
    const auto customText = QStringLiteral("自定义标签\nBatch B");
    edit->setPlainText(customText);
    QVERIFY(saveInfo->isEnabled());
    QCOMPARE(identityPreview->pixmap(Qt::ReturnByValue).cacheKey(), identityKey);
    QCOMPARE(calibrationPreview->pixmap(Qt::ReturnByValue).cacheKey(), calibrationKey);
    QVERIFY(infoPreview->pixmap(Qt::ReturnByValue).cacheKey() != infoKey);

    QTemporaryDir output;
    QVERIFY(output.isValid());
    const auto names = QrExportDlg::fileNames(item);
    QCOMPARE(names.size(), 3);
    const QString suffix = item.batchNumber + "-" +
                           QString(item.name).replace('/', '_') + ".png";
    const QStringList expectedNames{"Identification-" + suffix,
                                    "reagents-" + suffix,
                                    "reagents-with-info-" + suffix};
    QCOMPARE(names, expectedNames);
    QPushButton *buttons[] = {saveIdentity, saveCalibration, saveInfo};
    for (int i = 0; i < 3; ++i) {
      const auto path = output.filePath(names[i]);
      bool sawSaveDialog = false;
      QTimer pickerTimer;
      connect(&pickerTimer, &QTimer::timeout, &dialog, [&] {
        auto *picker = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (!picker)
          return;
        sawSaveDialog = picker->acceptMode() == QFileDialog::AcceptSave;
        picker->setDirectory(output.path());
        picker->selectFile(names[i]);
        QMetaObject::invokeMethod(picker, "accept", Qt::DirectConnection);
      });
      pickerTimer.start(0);
      buttons[i]->click();
      pickerTimer.stop();
      QVERIFY(sawSaveDialog);
      QVERIFY(QFileInfo::exists(path));
      const QImage image(path);
      if (i < 2) {
        QCOMPARE(image.convertToFormat(QImage::Format_Grayscale8),
                 (i == 0 ? identity : calibration).convertToFormat(QImage::Format_Grayscale8));
      } else {
        QCOMPARE(image.size(), QSize(1890, 945));
        QCOMPARE(image.dotsPerMeterX(), 23622);
        QVERIFY(hasDarkLabelText(image));
        QCOMPARE(image.convertToFormat(QImage::Format_RGB32),
                 QrExportDlg::renderLabel(calibration, customText));
      }
      const auto decoded = QrCodeSrv::decodeQrImageFile(path, &error);
      QVERIFY2(decoded.has_value(), qPrintable(error));
      if (i != 0)
        QCOMPARE(QByteArray::fromStdString(*decoded), payload);
      else
        QCOMPARE(QString::fromStdString(*decoded),
                 QString("%1 %2").arg(item.code, item.batchNumber));
    }
    QCOMPARE(QDir(output.path()).entryList({"*.png"}, QDir::Files).size(), 3);
  }
  void qrExportButtonOpensDialog() {
    CardPageWgt page;
    page.onEnter(EGenerate);
    auto *button = page.findChild<QPushButton *>("btnSaveQRGroup");
    QVERIFY(button);
    bool opened = false;
    QTimer dialogs;
    connect(&dialogs, &QTimer::timeout, &page, [&] {
      if (auto *preview = qobject_cast<QrExportDlg *>(QApplication::activeModalWidget())) {
        opened = true;
        preview->reject();
      }
    });
    dialogs.start(0);
    button->click();
    dialogs.stop();
    QVERIFY(opened);
    discardAndLeave(page);
  }
  void qrImageRoundTripPreservesV2Payload() {
    QByteArray encoded;
    QString error;
    QVERIFY2(ItemPackageCodec::encodeQr(fixture(), encoded, &error),
             qPrintable(error));
    std::string imageError;
    const auto path = directory.filePath("reagent.png");
    QCOMPARE(QrCodeSrv::writeQrCode(encoded.toStdString(), path.toStdString(),
                                    imageError),
             0);
    bool sawImage = false;
    const auto decoded = QrCodeSrv::decodeQrImageFile(
        path, &error, [&](const QImage &image) { sawImage = !image.isNull(); });
    QVERIFY2(decoded.has_value(), qPrintable(error));
    QVERIFY(sawImage);
    QCOMPARE(QByteArray::fromStdString(*decoded), encoded);
    ItemPo imported;
    QVERIFY(ItemPackageCodec::decodeQr(QByteArray::fromStdString(*decoded),
                                       imported, &error));
    QCOMPARE(imported.bindings.size(), 10);
  }
  void cardReadOnlyVerifiesAndKeepsCurrentItem() {
    auto imported = fixture();
    imported.code = "CARD";
    imported.name = "Card";
    imported.batchNumber = "CB";
    QByteArray bytes;
    QString error;
    QVERIFY2(ItemPackageCodec::encodeCard(imported, 3720, bytes, &error),
             qPrintable(error));
    const auto working = ItemEditSession::instance().current();
    const auto count = ItemRepository::instance().count();
    CardPageWgt page;
    page.onEnter(EGenerate);
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnReadCard_clicked"));
    QVERIFY(QMetaObject::invokeMethod(&page, "readData", Qt::DirectConnection,
                                      Q_ARG(QByteArray, bytes)));
    auto *preview = page.findChild<QTextBrowser *>("textBrowser_2");
    QVERIFY(preview);
    QVERIFY(preview->toPlainText().contains("Measure"));
    QVERIFY(!page.findChild<QPushButton *>("btnSaveReagent"));
    QVERIFY(!page.findChild<QPushButton *>("btnReview"));
    QVERIFY(!page.findChild<QPushButton *>("btnReview_2"));
    QCOMPARE(ItemRepository::instance().count(), count);
    QVERIFY(ItemEditSession::instance().current() == working);
    discardAndLeave(page);
  }
  void homeImportCreatesAndSelectsItem() {
    auto &session = ItemEditSession::instance();
    session.clear();
    auto candidate = fixture();
    candidate.name = "ImportNew";
    candidate.code = "IMPORTNEW";
    candidate.batchNumber = "NEW2026";
    candidate.measurements.clear();
    QString error;
    QByteArray package;
    QVERIFY2(ItemPackageCodec::encodeQr(candidate, package, &error),
             qPrintable(error));
    ItemPo imported;
    QVERIFY2(ItemPackageCodec::decodeQr(package, imported, &error),
             qPrintable(error));
    const auto previous = ItemRepository::instance().count();
    HomePageWgt home;
    QVERIFY(home.importItem(std::move(imported)));
    QCOMPARE(ItemRepository::instance().count(), previous + 1);
    QVERIFY(session.hasItem());
    QCOMPARE(session.current().name, QString("ImportNew"));
    QCOMPARE(session.current().curves.size(), 5);
    auto *table = home.findChild<QTableView *>("tableView");
    QVERIFY(table);
    QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
    QVERIFY(session.current().id > 0);
  }
  void homeDuplicateCanOverwriteWithoutCreatingAnotherItem() {
    auto &session = ItemEditSession::instance();
    session.clear();
    auto original = fixture();
    original.code = "IMPORTOVER";
    original.name = "BeforeImp";
    original.batchNumber = "OVER2026";
    QString error;
    SaveResult first;
    QVERIFY2(ItemRepository::instance().save({}, original, first, &error),
             qPrintable(error));
    const auto previousCount = ItemRepository::instance().count();

    auto replacement = fixture();
    replacement.code = original.code;
    replacement.name = "AfterImp";
    replacement.batchNumber = original.batchNumber;
    replacement.incubationTime = 333;
    replacement.measurements.clear();
    QByteArray package;
    QVERIFY2(ItemPackageCodec::encodeQr(replacement, package, &error),
             qPrintable(error));
    ItemPo decoded;
    QVERIFY2(ItemPackageCodec::decodeQr(package, decoded, &error),
             qPrintable(error));

    HomePageWgt home;
    bool confirmed = false;
    QTimer prompts;
    connect(&prompts, &QTimer::timeout, &home, [&] {
      if (confirmed)
        return;
      QWidget *modal = QApplication::activeModalWidget();
      if (!modal) {
        for (auto *widget : QApplication::topLevelWidgets())
          if (widget->isVisible() && widget->isModal()) {
            modal = widget;
            break;
          }
      }
      if (auto *box = qobject_cast<QMessageBox *>(modal))
        if (auto *yes = box->button(QMessageBox::Yes)) {
          confirmed = true;
          yes->click();
        }
    });
    prompts.start(0);
    const bool imported = home.importItem(std::move(decoded));
    prompts.stop();
    QVERIFY(confirmed);
    QVERIFY(imported);
    QCOMPARE(ItemRepository::instance().count(), previousCount);
    QVERIFY(session.hasItem());
    QCOMPARE(session.current().id, first.document.id);
    QCOMPARE(session.current().name, QString("AfterImp"));
    QCOMPARE(session.current().incubationTime, qint64(333));
    QVERIFY(session.current().measurements.isEmpty());
    ItemPo reloaded;
    QVERIFY2(
        ItemRepository::instance().load(first.document.id, reloaded, &error),
        qPrintable(error));
    QCOMPARE(reloaded.name, QString("AfterImp"));
    QCOMPARE(reloaded.measurements.size(), 0);
  }
  void homeDuplicateCanSaveAsNewReagent() {
    auto &session = ItemEditSession::instance();
    session.clear();
    auto original = fixture();
    original.code = "IMPORTCOPY";
    original.name = "CopyOrig";
    original.batchNumber = "COPY2026";
    original.measurements.clear();
    QString error;
    SaveResult first;
    QVERIFY2(ItemRepository::instance().save({}, original, first, &error),
             qPrintable(error));
    const auto previousCount = ItemRepository::instance().count();
    QByteArray package;
    QVERIFY2(ItemPackageCodec::encodeQr(original, package, &error),
             qPrintable(error));
    ItemPo decoded;
    QVERIFY2(ItemPackageCodec::decodeQr(package, decoded, &error),
             qPrintable(error));

    HomePageWgt home;
    bool declined = false;
    bool renamed = false;
    QTimer dialogDriver;
    connect(&dialogDriver, &QTimer::timeout, &home, [&] {
      QWidget *modal = QApplication::activeModalWidget();
      if (!modal) {
        for (auto *widget : QApplication::topLevelWidgets())
          if (widget->isVisible() && widget->isModal()) {
            modal = widget;
            break;
          }
      }
      if (!declined) {
        if (auto *box = qobject_cast<QMessageBox *>(modal))
          if (auto *no = box->button(QMessageBox::No)) {
            declined = true;
            no->click();
          }
      } else if (!renamed) {
        if (auto *dialog = qobject_cast<NewItemDlg *>(modal)) {
          auto *batch = dialog->findChild<QLineEdit *>("letBatch");
          auto *name = dialog->findChild<QLineEdit *>("letName");
          auto *code = dialog->findChild<QLineEdit *>("letCode");
          if (!batch || !name || !code)
            return;
          batch->setText("COPYNEW2026");
          name->setText("CopyNew");
          code->setText("NEWCOPY");
          renamed = true;
          QMetaObject::invokeMethod(dialog, "on_btnOk_clicked",
                                    Qt::DirectConnection);
        }
      }
    });
    dialogDriver.start(0);
    const bool imported = home.importItem(std::move(decoded));
    dialogDriver.stop();
    QVERIFY(declined);
    QVERIFY(renamed);
    QVERIFY(imported);
    QCOMPARE(ItemRepository::instance().count(), previousCount + 1);
    QVERIFY(session.hasItem());
    QCOMPARE(session.current().name, QString("CopyNew"));
    QCOMPARE(session.current().batchNumber, QString("COPYNEW2026"));
    QCOMPARE(session.current().code, QString("NEWCOPY"));
    QCOMPARE(session.current().curves.size(), first.document.curves.size());
    QVERIFY(session.current().id != first.document.id);
    ItemPo unchanged;
    QVERIFY2(
        ItemRepository::instance().load(first.document.id, unchanged, &error),
        qPrintable(error));
    QCOMPARE(unchanged.name, QString("CopyOrig"));
  }
  void htmlUsesOnlyProvidedDocumentAndEscapesText() {
    auto doc = fixture();
    doc.name = "<script>x</script>";
    doc.curves[0].name = "<curve>";
    doc.rangeProfiles[0].name = "<range>";
    const auto html = ItemInfoHtmlRenderer::buildHtml(doc);
    QVERIFY(html.contains("&lt;script&gt;x&lt;/script&gt;"));
    QVERIFY(html.contains("&lt;curve&gt;"));
    QVERIFY(html.contains("&lt;range&gt;"));
    QVERIFY(!html.contains("<script>"));
    QVERIFY(html.contains(QString::fromUtf8("未选择")) == false);
    QVERIFY(html.contains(QString::fromUtf8("参数")));
  }
};
int main(int argc, char **argv) {
  // Set before QApplication exists: macOS native panels do not expose a
  // reliable QFileDialog widget to the automated test.
  QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
  QApplication application(argc, argv);
  MeasDocumentUiTest test;
  return QTest::qExec(&test, argc, argv);
}
#include "MeasDocumentUiTest.moc"
