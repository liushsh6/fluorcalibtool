#include "edition.hpp"
#include "database/calibfit/core/ItemLimits.hpp"
#include "database/codec/ItemPackageCodec.h"
#include "database/po/ItemPo.h"
#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "widgets/dialog/CalibrationConfigDlg.h"
#include "widgets/page/CalibPageWgt.h"
#include "widgets/widget/SubItemWgt.h"
#include "widgets/widget/CoefficientEditorWgt.h"
#include "widgets/widget/TableViewClipboard.h"
#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLabel>
#include <QHeaderView>
#include <QStringList>
#include <QInputDialog>
#include <QItemSelection>
#include <QImage>
#include <QPainter>
#include <QStyleOptionViewItem>
#include <QSplitter>
#include <QScrollBar>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTableWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QtTest>
#include <cmath>
#include <memory>
#include <limits>

class CalibrationDocumentUiTest : public QObject {
  Q_OBJECT

public:
  static void initMain() {
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
  }

private:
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
    // Exercise the production paste path without the shared Windows clipboard.
    TableViewClipboard::pasteText(table, text);
  }
  static std::unique_ptr<QTimer>
  answerPrompt(QMessageBox::StandardButton answer, QString *message = nullptr,
               bool *saveAvailable = nullptr) {
    auto timer = std::make_unique<QTimer>();
    timer->setInterval(0);
    QObject::connect(
        timer.get(), &QTimer::timeout, qApp, [answer, message, saveAvailable] {
          auto *box =
              qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
          if (!box)
            return;
          if (message)
            *message = box->text();
          if (saveAvailable)
            *saveAvailable = box->button(QMessageBox::Save) != nullptr;
          if (auto *button = box->button(answer))
            button->click();
          else
            box->reject();
        });
    timer->start();
    return timer;
  }
private slots:
  void initTestCase() {
    // Match the application's layout metrics instead of the runner's defaults.
    QApplication::setStyle(QStringLiteral("Fusion"));
    auto font = QApplication::font();
    font.setPointSize(10);
    QApplication::setFont(font);
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(m_directory.filePath("ui.db"),
                                               &error),
             qPrintable(error));
    TableViewClipboard::install(qApp);
  }
  void cleanup() { ItemEditSession::instance().clear(); }
  void coefficientWorkspaceResizesWithoutLosingDraft() {
    // In CalibPageWgt the editor is a child. A top-level window would be
    // constrained by the desktop geometry and the native minimum window size.
    QWidget host;
    CoefficientEditorWgt editor(&host);
    using A = calibfit::FittingAlgo;
    QVector<double> origins;
    for (int i = 0; i < 12; ++i) origins.append(i * 10.0);
    editor.setResult(A::Poly, std::nullopt, origins, 5, true, {});
    host.resize(1600, 300);
    host.show();
    editor.resize(1300, 240);
    QTRY_COMPARE(editor.size(), QSize(1300, 240));
    auto *table = editor.findChild<QTableView *>("tableViewCoefficients");
    auto *toolbar = editor.findChild<QWidget *>("coefficientToolbar");
    auto *splitter = editor.findChild<QSplitter *>("coefficientSplitter");
    auto *edit = editor.findChild<QPushButton *>("btnEditCoefficients");
    auto *apply = editor.findChild<QPushButton *>("btnApplyCoefficients");
    auto *cancel = editor.findChild<QPushButton *>("btnCancelCoefficients");
    auto *copy = editor.findChild<QPushButton *>("btnCopyCoefficients");
    QVERIFY(table && toolbar && splitter && edit && apply && cancel && copy);
    QCOMPARE(table->horizontalHeader()->sectionResizeMode(0), QHeaderView::ResizeToContents);
    QVERIFY(!table->horizontalHeader()->stretchLastSection());
    const int originalWidth = table->columnWidth(1);
    QTRY_VERIFY(splitter->width() >= editor.width() - 16);
    if (FLUORCALIBTOOL_LITE) {
      QVERIFY(splitter->widget(0)->isHidden());
      QTRY_VERIFY(table->width() >= splitter->width() - 10);
    } else {
      splitter->setSizes({480, splitter->width() - splitter->handleWidth() - 480});
      QTRY_VERIFY(splitter->widget(0)->width() >= 400);
      QVERIFY(splitter->widget(0)->width() <= 480);
    }
    edit->click();
    QVERIFY(TableViewClipboard::pasteText(table, "0.00000000000000123456789"));
    QTRY_VERIFY(table->columnWidth(1) > originalWidth);
    const int coefficientWidth = table->columnWidth(1);
    const int originWidth = table->columnWidth(0);
    for (const QSize size : {QSize(1300,240), QSize(820,180), QSize(500,140),
                            QSize(1600,300)}) {
      editor.resize(size);
      QCoreApplication::processEvents();
      QCOMPARE(editor.size(), size);
      QVERIFY(toolbar->width() >= editor.width() - 16);
      QVERIFY(splitter->width() >= editor.width() - 16);
      QVERIFY(toolbar->geometry().bottom() < splitter->geometry().top());
      if (!FLUORCALIBTOOL_LITE) QVERIFY(splitter->widget(0)->width() <= 480);
      QVERIFY(table->width() > 100 && table->height() > 30);
      QVERIFY(table->verticalScrollBar()->maximum() > 0);
      QCOMPARE(table->columnWidth(0), originWidth);
      QCOMPARE(table->columnWidth(1), coefficientWidth);
      QVERIFY(table->model()->index(0, 1).data().toString() ==
              QStringLiteral("0.00000000000000123456789"));
      QVERIFY(editor.isEditing());
    }
    QVERIFY(!apply->isHidden() && copy->isHidden());
    QVERIFY(table->model()->index(0, 1).data(Qt::BackgroundRole).isValid());
    QVERIFY(!table->model()->index(0, 0).data(Qt::BackgroundRole).isValid());
    QVERIFY(!table->model()->index(0, 0).data(Qt::ForegroundRole).isValid());
    QVERIFY(!table->model()->index(0, 0).flags().testFlag(Qt::ItemIsEditable));
    cancel->click();
    QVERIFY(!edit->isHidden() && apply->isHidden());
    editor.setResult(A::Logist5P, std::nullopt, {}, 2, true, {});
    QCOMPARE(table->model()->rowCount(), 5);
    QCOMPARE(table->model()->columnCount(), 2);
    QVERIFY(!table->horizontalHeader()->stretchLastSection());
    QCOMPARE(table->horizontalHeader()->sectionResizeMode(1), QHeaderView::ResizeToContents);
    QTRY_VERIFY(table->columnWidth(1) < coefficientWidth);
    editor.resize(500, 140);
    QCoreApplication::processEvents();
    QCOMPARE(editor.size(), QSize(500,140));
    QVERIFY(table->verticalScrollBar()->maximum() > 0);
  }
  void coefficientDisplayAndCopyUseDecimalNotation() {
    using A = calibfit::FittingAlgo;
    CoefficientEditorWgt editor;
    auto *table = editor.findChild<QTableView *>("tableViewCoefficients");
    auto *edit = editor.findChild<QPushButton *>("btnEditCoefficients");
    auto *copy = editor.findChild<QPushButton *>("btnCopyCoefficients");
    QVERIFY(table && edit && copy);
    calibfit::Coefficients coefficients{};
    coefficients.scalar_count = 5;
    coefficients.scalars[0] = 6.38085685e18f;
    coefficients.scalars[1] = -4.6629367e-15f;
    coefficients.scalars[2] = std::numeric_limits<float>::denorm_min();
    coefficients.scalars[3] = std::numeric_limits<float>::max();
    coefficients.scalars[4] = 1.25f;
    editor.setResult(A::Logist5P, coefficients, {}, 2, true, {});
    for (int row = 0; row < 5; ++row) {
      const QString value = table->model()->index(row, 1).data().toString();
      QVERIFY(!value.contains(QLatin1Char('e'), Qt::CaseInsensitive));
      bool ok = false;
      const double parsed = value.toDouble(&ok);
      QVERIFY(ok);
      QCOMPARE(float(parsed), coefficients.scalars[row]);
    }
    QVERIFY(copy->isEnabled());
    const auto copied = editor.coefficientsText().split(QLatin1Char('\n'));
    QCOMPARE(copied.size(), 5);
    for (int row = 0; row < copied.size(); ++row) {
      QVERIFY(!copied.at(row).isEmpty());
      QVERIFY(!copied.at(row).contains(QLatin1Char('e'), Qt::CaseInsensitive));
      QCOMPARE(copied.at(row), table->model()->index(row, 1).data().toString());
    }
    edit->click();
    calibfit::Coefficients restored{};
    QString error;
    QVERIFY2(editor.readCoefficients(restored, error), qPrintable(error));
    for (int row = 0; row < 5; ++row)
      QCOMPARE(restored.scalars[row], coefficients.scalars[row]);
    table->model()->setData(table->model()->index(0, 1), QStringLiteral("2.5e-10"));
    const QString pasted = table->model()->index(0, 1).data().toString();
    QCOMPARE(table->horizontalHeader()->sectionResizeMode(1), QHeaderView::ResizeToContents);
    QVERIFY(!pasted.contains(QLatin1Char('e'), Qt::CaseInsensitive));
    QCOMPARE(float(pasted.toDouble()), 2.5e-10f);
    // A decimal draft is preserved until Apply; invalid input is not
    // silently rounded to zero, infinity, or a different coefficient.
    const auto index = table->model()->index(0, 1);
    for (const QString invalid : {QStringLiteral("nan"), QStringLiteral("1e100"),
                                  QStringLiteral("1e-100"), QStringLiteral("")}) {
      QVERIFY(table->model()->setData(index, invalid));
      QVERIFY(!editor.readCoefficients(restored, error));
    }
    QVERIFY(table->model()->setData(index, QStringLiteral("0")));
    QVERIFY(editor.readCoefficients(restored, error));
    QCOMPARE(restored.scalars[0], 0.0f);
  }
  void coefficientTableMatchesAllAlgorithms() {
    using A = calibfit::FittingAlgo;
    CoefficientEditorWgt editor;
    auto *table = editor.findChild<QTableView *>("tableViewCoefficients");
    QVERIFY(table);
    QVERIFY(!editor.findChild<QPushButton *>("btnPasteCoefficients"));
    QCOMPARE(table->horizontalHeader()->defaultAlignment(), Qt::Alignment(Qt::AlignCenter));
    QCOMPARE(table->verticalHeader()->defaultAlignment(), Qt::Alignment(Qt::AlignCenter));
    auto checkAlignment = [&] {
      for (int row = 0; row < table->model()->rowCount(); ++row) {
        QVERIFY(!table->model()->index(row, 0).data(Qt::ForegroundRole).isValid());
        for (int col = 0; col < table->model()->columnCount(); ++col)
          QCOMPARE(table->model()->index(row, col).data(Qt::TextAlignmentRole).toInt(),
                   int(Qt::AlignCenter));
      }
    };
    const int scalarCounts[] = {2,2,2,2,3,3,4,5,5,4};
    for (int i = 0; i < 10; ++i) {
      editor.setResult(A(i + 1), std::nullopt, {}, 2, true, {});
      checkAlignment();
      QCOMPARE(table->model()->rowCount(), scalarCounts[i]);
      QCOMPARE(table->model()->columnCount(), 2);
      QCOMPARE(table->model()->index(0, 0).data().toString(),
               i == 0 ? QStringLiteral("k") : QStringLiteral("a"));
      QVERIFY(!table->model()->index(0, 0).flags().testFlag(Qt::ItemIsEditable));
    }
    for (const auto algo : {A::MultiLine, A::SplineCubic, A::Poly}) {
      editor.setResult(algo, std::nullopt, {0,20,50}, 5, true, {});
      checkAlignment();
      QCOMPARE(table->model()->rowCount(), 3);
      QCOMPARE(table->model()->columnCount(),
               algo == A::MultiLine ? 4 : algo == A::SplineCubic ? 6 : 8);
      const int last = table->model()->columnCount() - 1;
      QCOMPARE(table->model()->headerData(last, Qt::Horizontal).toString(), QStringLiteral("R²"));
      QCOMPARE(table->model()->index(0, last).data().toString(), QStringLiteral("N/A"));
      QVERIFY(!table->model()->index(2, 0).flags().testFlag(Qt::ItemIsEditable));
    }
  }
  void coefficientsCanBeEnteredWithoutCalibrationSamples() {
    auto input = fixture();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *table = page.findChild<QTableView *>("tableViewCoefficients");
    auto *edit = page.findChild<QPushButton *>("btnEditCoefficients");
    QVERIFY(table && edit && edit->isEnabled());
    edit->click();
    QVERIFY(TableViewClipboard::pasteText(table, "2e0\n-1e0"));
    page.findChild<QPushButton *>("btnApplyCoefficients")->click();
    const auto &curve = session.current().curves[0];
    QVERIFY(curve.points.isEmpty());
    QVERIFY(curve.coefficients.has_value());
    QCOMPARE(curve.coefficients->scalars[0], 2.0f);
    QCOMPARE(curve.coefficients->scalars[1], -1.0f);
    auto *verify = page.findChild<QTableView *>("tableViewVerify");
    verify->model()->setData(verify->model()->index(0, 0), 19.0);
    page.findChild<QPushButton *>("btnCalcX")->click();
    QCOMPARE(verify->model()->index(0, 1).data().toDouble(), 10.0);
    QCOMPARE(page.findChild<QLineEdit *>("ledBiasR")->text(), QStringLiteral("N/A"));
  }
  void manualCoefficientsApplyAtomicallyAndRefreshVerification() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.points = {{1, 3}, {2, 5}, {3, 7}};
    calibfit::PcModelAdapter model;
    QVERIFY(model.fit(calibfit::FittingAlgo::Linear, {1,2,3}, {3,5,7}));
    curve.coefficients = model.coefficients();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *table = page.findChild<QTableView *>("tableViewCoefficients");
    auto *edit = page.findChild<QPushButton *>("btnEditCoefficients");
    auto *apply = page.findChild<QPushButton *>("btnApplyCoefficients");
    auto *cancel = page.findChild<QPushButton *>("btnCancelCoefficients");
    auto *verify = page.findChild<QTableView *>("tableViewVerify");
    QVERIFY(table && edit && apply && cancel && verify);
    QCOMPARE(table->model()->rowCount(), 2);
    QCOMPARE(table->model()->columnCount(), 2);
    QVERIFY(!table->model()->index(0, 1).flags().testFlag(Qt::ItemIsEditable));
    verify->model()->setData(verify->model()->index(0, 0), 13.0);
    page.findChild<QPushButton *>("btnCalcX")->click();
    edit->click();
    QVERIFY(table->model()->index(0, 1).flags().testFlag(Qt::ItemIsEditable));
    QVERIFY(TableViewClipboard::pasteText(table, "3\n1"));
    QCOMPARE(session.current().curves[0].coefficients->scalars[0], 2.0f);
    cancel->click();
    QCOMPARE(table->model()->index(0, 1).data().toDouble(), 2.0);
    edit->click();
    QVERIFY(TableViewClipboard::pasteText(table, "3\n1"));
    apply->click();
    QCOMPARE(session.current().curves[0].coefficients->scalars[0], 3.0f);
    QCOMPARE(verify->model()->index(0, 1).data().toDouble(), 4.0);
    QCOMPARE(page.findChild<QLineEdit *>("ledBiasR")->text(), QStringLiteral("-0.750000"));
    edit->click();
    QVERIFY(TableViewClipboard::pasteText(table, "0\n1"));
    auto prompt = answerPrompt(QMessageBox::Ok);
    apply->click();
    QCOMPARE(session.current().curves[0].coefficients->scalars[0], 3.0f);
    QVERIFY(table->model()->index(0, 1).flags().testFlag(Qt::ItemIsEditable));
    cancel->click();
  }
  void manualSegmentCoefficientsKeepOrigins() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::MultiLine);
    curve.lineMax = 50;
    curve.points = {{0,1},{10,11},{20,21},{30,35},{40,55},{50,75}};
    curve.breakpoints = {20};
    calibfit::PcModelAdapter model;
    QVERIFY(model.fit(calibfit::FittingAlgo::MultiLine, {0,10,20,30,40,50},
                      {1,11,21,35,55,75}, {20}));
    curve.coefficients = model.coefficients();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *table = page.findChild<QTableView *>("tableViewCoefficients");
    QVERIFY(table);
    QCOMPARE(table->model()->rowCount(), 2);
    QCOMPARE(table->model()->columnCount(), 4);
    QCOMPARE(table->model()->headerData(3, Qt::Horizontal).toString(), QStringLiteral("R²"));
    const auto before = table->model()->index(0, 3).data().toString();
    auto *editor = page.findChild<CoefficientEditorWgt *>();
    auto *copy = page.findChild<QPushButton *>("btnCopyCoefficients");
    QVERIFY(editor && copy && copy->isEnabled());
    const auto copied = editor->coefficientsText().split(QLatin1Char('\n'));
    QCOMPARE(copied.size(), 2);
    for (int row = 0; row < copied.size(); ++row) {
      const auto cells = copied.at(row).split(QLatin1Char('\t'));
      QCOMPARE(cells.size(), 2);
      for (int col = 0; col < cells.size(); ++col) {
        QVERIFY(!cells.at(col).isEmpty());
        QCOMPARE(cells.at(col), table->model()->index(row, col + 1).data().toString());
      }
    }
    page.findChild<QPushButton *>("btnEditCoefficients")->click();
    QVERIFY(!table->model()->index(0, 3).flags().testFlag(Qt::ItemIsEditable));
    QVERIFY(!table->model()->index(0, 3).data(Qt::BackgroundRole).isValid());
    QVERIFY(!table->model()->setData(table->model()->index(0, 3), QStringLiteral("1")));
    QVERIFY(!table->model()->index(1, 0).flags().testFlag(Qt::ItemIsEditable));
    QCOMPARE(table->model()->index(1, 0).data().toDouble(), 20.0);
    QVERIFY(TableViewClipboard::pasteText(table, "2\t1\n3\t-19"));
    page.findChild<QPushButton *>("btnApplyCoefficients")->click();
    const auto &result = session.current().curves[0];
    QCOMPARE(result.breakpoints, QVector<double>{20.0});
    QCOMPARE(result.coefficients->segments[1].coeffs[0], 3.0f);
    QCOMPARE(result.coefficients->segments[1].coeffs[1], -19.0f);
    QCOMPARE(table->model()->index(0, 3).data().toString(), QStringLiteral("-1.000000"));
    QVERIFY(table->model()->index(0, 3).data().toString() != before);
    page.findChild<QPushButton *>("btnEditCoefficients")->click();
    QVERIFY(TableViewClipboard::pasteText(table, "2\t1\n3\t0"));
    auto prompt = answerPrompt(QMessageBox::Ok);
    page.findChild<QPushButton *>("btnApplyCoefficients")->click();
    QCOMPARE(session.current().curves[0].coefficients->segments[1].coeffs[1], -19.0f);
    page.findChild<QPushButton *>("btnCancelCoefficients")->click();
  }
  void twentyCalibrationPointsFitAndShowAllDeviations() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.lineMax = 20;
    for (int i = 0; i < 20; ++i)
      curve.points.append({double(i + 1), double(2 * (i + 1) + 1)});
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *points = page.findChild<QTableView *>("tableViewCalib");
    auto *x = page.findChild<QTableView *>("tableViewSolubility");
    auto *y = page.findChild<QTableView *>("tableViewReactivity");
    QVERIFY(points && x && y);
    QCOMPARE(points->model()->rowCount(), 20);
    QCOMPARE(x->model()->rowCount(), 20);
    QCOMPARE(y->model()->rowCount(), 20);
    QVector<double> responses(20, std::numeric_limits<double>::quiet_NaN());
    responses[19] = 41.0;
    QVERIFY(page.importSolutionResponses({0}, {responses}));
    QCOMPARE(points->model()->index(19, 0).data().toDouble(), 20.0);
    QCOMPARE(points->model()->index(19, 1).data().toDouble(), 41.0);
    QVERIFY(!page.importSolutionResponses({0}, {QVector<double>(21, 1.0)}));
    QString failure;
    const auto prompt = answerPrompt(QMessageBox::Ok, &failure);
    page.findChild<QPushButton *>("btnFitting")->click();
    QVERIFY2(failure.isEmpty(), qPrintable(failure));
    QCOMPARE(session.current().curves[0].points.size(), 20);
    QVERIFY(session.current().curves[0].coefficients.has_value());
    QCOMPARE(x->model()->index(19, 1).data().toDouble(), 20.0);
    QCOMPARE(y->model()->index(19, 1).data().toDouble(), 41.0);
  }
  void transferredResponsesKeepSolutionRowsAndConcentrations() {
    auto input = fixture();
    input.curves[0].points = {{1, 10}, {2, 20}, {3, 30}};
    calibfit::PcModelAdapter model;
    QVERIFY(model.fit(calibfit::FittingAlgo::Linear, {1, 2, 3}, {10, 20, 30}));
    input.curves[0].coefficients = model.coefficients();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    const double missing = std::numeric_limits<double>::quiet_NaN();
    QVERIFY(page.importSolutionResponses({0}, {{11, missing, 33, 44}}));
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    QCOMPARE(table->model()->index(0, 0).data().toDouble(), 1.0);
    QCOMPARE(table->model()->index(0, 1).data().toDouble(), 11.0);
    QCOMPARE(table->model()->index(1, 1).data().toDouble(), 20.0);
    QCOMPARE(table->model()->index(2, 1).data().toDouble(), 33.0);
    QVERIFY(!table->model()->index(3, 0).data().isValid());
    QCOMPARE(table->model()->index(3, 1).data().toDouble(), 44.0);
    QVERIFY(!session.current().curves[0].coefficients.has_value());
    table->model()->setData(table->model()->index(3, 0), 4.0);
    QCOMPARE(session.current().curves[0].points.size(), 4);
    QCOMPARE(session.current().curves[0].points[3].response.toDouble(), 44.0);
  }
  void newCurveTransferDoesNotInventConcentrations() {
    auto input = fixture();
    input.curves.clear();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    QVERIFY(page.importSolutionResponses({-1}, {{12.0, 34.0}}));
    QCOMPARE(session.current().curves.size(), 1);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    QVERIFY(!table->model()->index(0, 0).data().isValid());
    QCOMPARE(table->model()->index(0, 1).data().toDouble(), 12.0);
    QVERIFY(!table->model()->index(1, 0).data().isValid());
    QCOMPARE(table->model()->index(1, 1).data().toDouble(), 34.0);
    table->model()->setData(table->model()->index(0, 0), 0.0);
    table->model()->setData(table->model()->index(1, 0), 10.0);
    QCOMPARE(session.current().curves[0].points.size(), 2);
    QCOMPARE(session.current().curves[0].points[0].concentration.toDouble(), 0.0);
  }
  void batchTransferPersistsPartialPointsAndPreservesSolutionSlots() {
    auto input = fixture();
    input.name = input.code = QStringLiteral("BatchXY");
    auto second = input.curves.first();
    second.id = TemporaryIdAllocator(input).next();
    second.name = QStringLiteral("Second");
    input.curves.append(second);
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    auto *list = page.findChild<QListWidget *>("listSubItem");
    QVERIFY(table && list);
    auto *model = table->model();
    model->setData(model->index(0, 0), 0.0);
    model->setData(model->index(2, 0), 20.0);
    list->setCurrentRow(1);
    model->setData(model->index(0, 0), 5.0);
    model->setData(model->index(2, 0), 50.0);
    QVERIFY(page.save());
    QVERIFY(!session.isDirty());
    const auto before = session.current();
    const double missing = std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!page.importSolutionResponses({0, 0}, {{1}, {2}}));
    QVERIFY(session.current() == before);
    QVERIFY(!page.importSolutionResponses({0, 1}, {{1}}));
    QVERIFY(session.current() == before);
    QVERIFY(page.importSolutionResponses({0, 1, -1, -1},
        {{12, missing, 34}, {56, missing, 78}, {missing, missing, 90}, {100}}));
    QCOMPARE(session.current().curves.size(), 4);
    QCOMPARE(session.current().curves[0].points[0].concentration.toDouble(), 0.0);
    QCOMPARE(session.current().curves[0].points[2].response.toDouble(), 34.0);
    QCOMPARE(session.current().curves[1].points[2].concentration.toDouble(), 50.0);
    QCOMPARE(session.current().curves[1].points[2].response.toDouble(), 78.0);
    QVERIFY(session.current().curves[2].points[0].empty());
    QVERIFY(session.current().curves[2].points[1].empty());
    QVERIFY(session.current().curves[2].points[2].concentration.isNull());
    QCOMPARE(session.current().curves[2].points[2].response.toDouble(), 90.0);
    QVERIFY(session.current().curves[3].points[0].concentration.isNull());
    QVERIFY(session.current().curves[2].id != session.current().curves[3].id);
    list->setCurrentRow(2);
    QVERIFY(!model->index(2, 0).data().isValid());
    QCOMPARE(model->index(2, 1).data().toDouble(), 90.0);
    QString failure;
    {
      auto prompt = answerPrompt(QMessageBox::Ok, &failure);
      page.findChild<QPushButton *>("btnFitting")->click();
    }
    QCOMPARE(failure, QStringLiteral("第3行浓度未填写完整。"));
    QVERIFY(page.save());
    const auto saved = session.current();
    ItemPo loaded;
    QString error;
    QVERIFY2(ItemRepository::instance().load(saved.id, loaded, &error), qPrintable(error));
    QVERIFY(loaded == saved);
    QCOMPARE(loaded.curves[2].points.size(), 3);
    QVERIFY(loaded.curves[2].points[2].concentration.isNull());
    QCOMPARE(loaded.curves[2].points[2].response.toDouble(), 90.0);
    list->setCurrentRow(0);
    QCOMPARE(model->index(0, 0).data().toDouble(), 0.0);
    QVERIFY(!model->index(1, 0).data().isValid());
    QCOMPARE(model->index(2, 1).data().toDouble(), 34.0);
  }
  void verificationButtonsKeepSpacingAtMinimumSize() {
    CalibPageWgt page;
    page.show();
    page.resize(page.minimumSizeHint());
    auto *calcY = page.findChild<QPushButton *>("btnCalcY");
    auto *clear = page.findChild<QPushButton *>("btnClear");
    auto *calcX = page.findChild<QPushButton *>("btnCalcX");
    auto *layout = page.findChild<QHBoxLayout *>("horizontalLayout_3");
    QVERIFY(calcY && clear && calcX && layout);
    const auto *calcYItem = layout->itemAt(layout->indexOf(calcY));
    const auto *clearItem = layout->itemAt(layout->indexOf(clear));
    const auto *calcXItem = layout->itemAt(layout->indexOf(calcX));
    QVERIFY(calcYItem && clearItem && calcXItem);

    // Native styles can extend a button's widget geometry past its layout item.
    const auto gap = [](const QLayoutItem *left, const QLayoutItem *right) {
      return right->geometry().left() - left->geometry().right() - 1;
    };
    QTRY_VERIFY(gap(calcYItem, clearItem) >= 8);
    QTRY_VERIFY(gap(clearItem, calcXItem) >= 8);
    for (auto *button : {calcY, clear, calcX})
      QVERIFY(button->width() >= button->minimumSizeHint().width());
  }
  void verificationAppliesFactorWithoutChangingCurve() {
    auto input = fixture();
    input.curves[0].points = {{0, 0}, {5, 10}, {10, 20}};
    input.curves[0].lineMin = 0;
    input.curves[0].lineMax = 10;
    calibfit::PcModelAdapter model;
    QVERIFY(model.fit(calibfit::FittingAlgo::Linear, {0, 5, 10}, {0, 10, 20}));
    input.curves[0].coefficients = model.coefficients();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    const auto before = session.current();
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *factor = page.findChild<QDoubleSpinBox *>("dsbxYCoefficient");
    auto *table = page.findChild<QTableView *>("tableViewVerify");
    QCOMPARE(table->model()->rowCount(), 100);
    QCOMPARE(factor->value(), 1.0);
    factor->setValue(1.2);
    table->model()->setData(table->model()->index(0, 0), 0.0);
    table->model()->setData(table->model()->index(2, 0), 10.0);
    table->model()->setData(table->model()->index(99, 0), 20.0);
    page.findChild<QPushButton *>("btnCalcX")->click();
    QVERIFY(std::abs(table->model()->index(0, 1).data().toDouble()) < 1e-5);
    QVERIFY(!table->model()->index(1, 1).data().isValid());
    QVERIFY(std::abs(table->model()->index(2, 1).data().toDouble() - 6.0) < 1e-5);
    QVERIFY(std::abs(table->model()->index(99, 1).data().toDouble() - 10.0) < 1e-5);
    page.findChild<QPushButton *>("btnCalcY")->click();
    QVERIFY(std::abs(table->model()->index(2, 0).data().toDouble() - 10.0) < 1e-5);
    QVERIFY(std::abs(table->model()->index(99, 0).data().toDouble() - 20.0 / 1.2) < 1e-5);
    factor->setValue(0.8);
    table->model()->setData(table->model()->index(99, 0), 24.0);
    page.findChild<QPushButton *>("btnCalcX")->click();
    QVERIFY(std::abs(table->model()->index(99, 1).data().toDouble() - 9.6) < 1e-5);
    page.findChild<QPushButton *>("btnClear")->click();
    QVERIFY(!table->model()->index(99, 0).data().isValid());
    QVERIFY(!table->model()->index(99, 1).data().isValid());
    QVERIFY(session.current() == before);
  }
  void fittingResultTabsStayConsistentAcrossAlgorithms() {
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(fixture()));
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *tabs = page.findChild<QTabWidget *>("tabWidget");
    auto *algorithms = page.findChild<QComboBox *>("cbbFittingAlgo");
    auto *coefficients = page.findChild<QWidget *>("tab");
    auto *deviation = page.findChild<QWidget *>("tab_2");
    QVERIFY(tabs && algorithms && coefficients && deviation);
    for (int index = 0; index < algorithms->count(); ++index) {
      algorithms->setCurrentIndex(index);
      QCOMPARE(tabs->count(), 2);
      QCOMPARE(tabs->widget(0), coefficients);
      QCOMPARE(tabs->widget(1), deviation);
      QVERIFY(tabs->isTabVisible(0));
      QVERIFY(tabs->isTabVisible(1));
    }
  }
  void segmentedAlgorithmsOfferTwelveSegmentsWithEnoughPoints() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.lineMax = 150;
    for (int i = 0; i < 16; ++i)
      curve.points.append({i * 10.0, i * 15.0 + 2.0});
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *algorithms = page.findChild<QComboBox *>("cbbFittingAlgo");
    auto *count = page.findChild<QComboBox *>("comboSegmentCount");
    QVERIFY(algorithms && count);
    for (const auto *name : {"11.三次样条", "12.分段线性", "13.分段多项式"}) {
      const int index = algorithms->findText(
          QCoreApplication::translate("CalibPageWgt", name));
      QVERIFY(index >= 0);
      algorithms->setCurrentIndex(index);
      QVERIFY(count->findData(12) >= 0);
      if (QString::fromUtf8(name).startsWith("11"))
        QVERIFY(count->findData(1) >= 0);
    }
  }
  void inlineSegmentFittingRecalculatesVerification() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::MultiLine);
    curve.points = {{0, 1}, {10, 11}, {20, 21}, {30, 35}, {40, 55}, {50, 75}};
    curve.breakpoints = {20};
    curve.lineMax = 50;
    calibfit::PcModelAdapter fit;
    fit.setDomain(0, 50);
    QVERIFY(fit.fit(calibfit::FittingAlgo::MultiLine, {0,10,20,30,40,50},
                    {1,11,21,35,55,75}, {20}));
    curve.coefficients = fit.coefficients();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *count = page.findChild<QComboBox *>("comboSegmentCount");
    auto *verify = page.findChild<QTableView *>("tableViewVerify");
    QVERIFY(count && verify);
    QVERIFY(!page.findChild<QCheckBox *>("chkLiveFit"));
    QVERIFY(!page.findChild<QCheckBox *>("chkAutoVerify"));
    QCOMPARE(count->currentData().toInt(), 2);
    QVERIFY(!page.findChild<QComboBox *>("comboPreviewRange"));
    auto *previewMin = page.findChild<QDoubleSpinBox *>("spinXMin");
    auto *previewMax = page.findChild<QDoubleSpinBox *>("spinXMax");
    QVERIFY(previewMin && previewMax);
    QCOMPARE(previewMin->value(), double(session.current().curves[0].lineMin));
    QCOMPARE(previewMax->value(), double(session.current().curves[0].lineMax));
    auto *restore = page.findChild<QPushButton *>("btnResetSegments");
    QVERIFY(restore);
    QVERIFY(restore->isHidden());
    verify->model()->setData(verify->model()->index(99, 0), 35.0);
    page.findChild<QPushButton *>("btnCalcX")->click();
    page.findChild<QPushButton *>("btnEditBreakpoints")->click();
    auto *knot = page.findChild<QComboBox *>("comboBreakpoint1");
    QVERIFY(knot);
    QVERIFY(knot->findData(30.0) >= 0);
    knot->setCurrentIndex(knot->findData(30.0));
    QCOMPARE(page.findChild<QComboBox *>("comboBreakpoint1"), knot);
    QCOMPARE(session.current().curves[0].breakpoints, QVector<double>{30.0});
    QCOMPARE(verify->model()->index(99, 0).data().toDouble(), 35.0);
    calibfit::PcModelAdapter expected;
    const auto &result = session.current().curves[0];
    QVERIFY(expected.create(calibfit::FittingAlgo::MultiLine, *result.coefficients));
    expected.setDomain(result.lineMin, result.lineMax);
    QVERIFY(std::abs(verify->model()->index(99, 1).data().toDouble() -
                    expected.inverse(35.0)) < 1e-5);
    auto *factor = page.findChild<QDoubleSpinBox *>("dsbxYCoefficient");
    QVERIFY(factor);
    factor->setValue(1.2);
    QCOMPARE(verify->model()->index(99, 0).data().toDouble(), 35.0);
    QVERIFY(std::abs(verify->model()->index(99, 1).data().toDouble() -
                    expected.inverse(35.0, 1.2)) < 1e-5);
    factor->setValue(1.0);
    auto *undo = page.findChild<QToolButton *>("btnUndoSegments");
    auto *redo = page.findChild<QToolButton *>("btnRedoSegments");
    QVERIFY(undo && redo);
    undo->click();
    QCOMPARE(session.current().curves[0].breakpoints, QVector<double>{20.0});
    redo->click();
    QCOMPARE(session.current().curves[0].breakpoints, QVector<double>{30.0});
    QVERIFY(count->findData(3) >= 0);
    count->setCurrentIndex(count->findData(3));
    QCOMPARE(session.current().curves[0].breakpoints.size(), 2);
    QVERIFY(session.current().curves[0].coefficients.has_value());
    QVERIFY(verify->model()->index(99, 1).data().isValid());
    QVERIFY(restore->isHidden());
    QCOMPARE(verify->model()->index(99, 0).data().toDouble(), 35.0);
    undo->click();
    QCOMPARE(count->currentData().toInt(), 2);
    QCOMPARE(session.current().curves[0].breakpoints, QVector<double>{30.0});
    QVERIFY(verify->model()->index(99, 1).data().isValid());
    auto *points = page.findChild<QTableView *>("tableViewCalib");
    QVERIFY(points);
    points->model()->setData(points->model()->index(6, 0), 60.0);
    QVERIFY(!verify->model()->index(99, 1).data().isValid());
    QVERIFY(!restore->isHidden());
    QCOMPARE(verify->model()->index(99, 0).data().toDouble(), 35.0);
    points->model()->setData(points->model()->index(6, 0), QVariant());
    QVERIFY(verify->model()->index(99, 1).data().isValid());
    QVERIFY(restore->isHidden());
  }
  void inlinePolynomialDegreeUsesSameFitAndPreservesInputOnPendingEdit() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.method = qint64(calibfit::FittingAlgo::Poly);
    curve.degree = 2;
    curve.lineMax = 10;
    for (int i = 0; i <= 10; ++i)
      curve.points.append({double(i), 1 + 2.0 * i + 0.1 * i * i});
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(ETest);
    auto *degree = page.findChild<QComboBox *>("comboDegree");
    auto *count = page.findChild<QComboBox *>("comboSegmentCount");
    auto *verify = page.findChild<QTableView *>("tableViewVerify");
    QVERIFY(degree && count && verify);
    QCOMPARE(count->currentData().toInt(), 1);
    degree->setCurrentIndex(degree->findData(3));
    QCOMPARE(session.current().curves[0].degree, qint64(3));
    QVERIFY(session.current().curves[0].coefficients.has_value());
    verify->model()->setData(verify->model()->index(0, 1), 5.0);
    page.findChild<QPushButton *>("btnCalcY")->click();
    QVERIFY(verify->model()->index(0, 0).data().isValid());
    degree->setCurrentIndex(degree->findData(2));
    QCOMPARE(session.current().curves[0].degree, qint64(2));
    QCOMPARE(verify->model()->index(0, 1).data().toDouble(), 5.0);
    QVERIFY(std::abs(verify->model()->index(0, 0).data().toDouble() - 13.5) < 1e-4);
  }
  void clipboardBlankRowsRetainSolutionNumbersWhenFittingAndSaving() {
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
    QCOMPARE(points.size(), 5);
    QCOMPARE(points[0].concentration.toDouble(), 0.0);
    QCOMPARE(points[0].response.toDouble(), 0.0);
    QVERIFY(points[1].empty());
    QCOMPARE(points[2].concentration.toDouble(), 1.0);
    QCOMPARE(points[2].response.toDouble(), 3.0);
    QVERIFY(points[3].empty());
    QCOMPARE(points[4].concentration.toDouble(), 2.0);
    QCOMPARE(points[4].response.toDouble(), 5.0);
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
    QCOMPARE(loaded.curves.first().points.size(), 5);
    QVERIFY(loaded.curves.first().points == points);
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
    QCOMPARE(points.size(), 3);
    QVERIFY(points[0].empty());
    QCOMPARE(points[0].id, original[0].id);
    QCOMPARE(points[1].id, original[1].id);
    QCOMPARE(points[2].id, original[2].id);
    page.save();
    QVERIFY(!session.isDirty());
    ItemPo loaded;
    QVERIFY2(ItemRepository::instance().load(session.current().id, loaded, &error),
             qPrintable(error));
    QVERIFY(loaded.curves.first().points == points);
    for (int i = 0; i < points.size(); ++i)
      QCOMPARE(loaded.curves.first().points[i].id, original[i].id);
  }
  void invalidClipboardRowCannotBeFitted_data() {
    QTest::addColumn<QString>("text");
    QTest::newRow("invalid-concentration") << QStringLiteral("bad\t7");
    QTest::newRow("invalid-response") << QStringLiteral("3\tbad");
    QTest::newRow("nan") << QStringLiteral("3\tnan");
    QTest::newRow("infinity") << QStringLiteral("inf\t7");
    QTest::newRow("overflow") << QStringLiteral("3\t1e9999");
  }
  void invalidClipboardRowCannotBeFitted() {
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
    auto expected = original;
    // A valid X is an independent edit even when the following Y is invalid.
    const bool validX = text.startsWith(QStringLiteral("3\t"));
    if (validX) {
      FittPointPo point;
      point.concentration = 3.0;
      expected.curves[0].points.append(point);
    }
    QVERIFY(session.current() == expected);
    QCOMPARE(changed.count(), validX ? 1 : 0);
    QTimer::singleShot(0, [] {
      if (auto *box =
              qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        box->accept();
    });
    page.findChild<QPushButton *>("btnFitting")->click();
    QVERIFY(session.current() == expected);
    QCOMPARE(changed.count(), validX ? 1 : 0);
  }
  void switchingCurvesNotifiesPointViewWithoutPublishingEdits() {
    auto input = fixture();
    input.curves[0].points = {{1, 11}, {2, 21}, {3, 31}};
    FittingPo second;
    second.id = TemporaryIdAllocator(input).next();
    second.name = QStringLiteral("Second");
    second.points = {{1, 22}, {2, 42}};
    input.curves.append(second);
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    QItemSelection notified;
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *list = page.findChild<QListWidget *>("listSubItem");
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    QVERIFY(list && table);
    auto *model = table->model();
    QSignalSpy published(&session, &ItemEditSession::itemChanged);
    // Reading the model alone misses stale cells when the view isn't notified.
    connect(model, &QAbstractItemModel::dataChanged, table,
            [&notified](const QModelIndex &first, const QModelIndex &last) {
              notified.select(first, last);
            });
    list->setCurrentRow(1);
    QCOMPARE(model->index(0, 1).data().toDouble(), 22.0);
    QVERIFY(notified.contains(model->index(0, 1)));
    for (int col = 0; col < 2; ++col) {
      QVERIFY(!model->index(2, col).data().isValid());
      QVERIFY(notified.contains(model->index(2, col)));
    }
    notified.clear();
    list->setCurrentRow(0);
    QCOMPARE(model->index(0, 1).data().toDouble(), 11.0);
    QCOMPARE(model->index(2, 1).data().toDouble(), 31.0);
    QVERIFY(notified.contains(model->index(0, 1)));
    QVERIFY(notified.contains(model->index(2, 1)));
    QCOMPARE(published.count(), 0);
  }
  void clearingPointsPublishesValueListAndKeepsLastFit() {
    auto input = fixture();
    auto &curve = input.curves[0];
    curve.points = {{1, 3}, {2, 5}, {3, 7}};
    calibfit::PcModelAdapter model;
    QVERIFY(model.fit(calibfit::FittingAlgo::Linear, {1, 2, 3}, {3, 5, 7}));
    curve.coefficients = model.coefficients();
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    QToolButton button;
    CalibPageWgt page;
    page.bindButton(QStringLiteral("Calib"), &button);
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    QVERIFY(table);
    QSignalSpy notified(table->model(), &QAbstractItemModel::dataChanged);
    QSignalSpy published(&session, &ItemEditSession::itemChanged);
    page.findChild<QPushButton *>("btnClearFP")->click();
    QVERIFY(!notified.isEmpty());
    QCOMPARE(published.count(), 1);
    const auto &result = session.current().curves.first();
    QVERIFY(result.points.isEmpty());
    QVERIFY(result.coefficients.has_value());
    QCOMPARE(result.coefficients->scalars[0], model.coefficients().scalars[0]);
  }
  void autoSortPublishesOrderedPointValues() {
    auto input = fixture();
    input.curves[0].points = {{3, 7}, {1, 3}, {2, 5}};
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    QToolButton button;
    CalibPageWgt page;
    page.bindButton(QStringLiteral("Calib"), &button);
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    QVERIFY(table);
    QSignalSpy notified(table->model(), &QAbstractItemModel::dataChanged);
    QSignalSpy published(&session, &ItemEditSession::itemChanged);
    page.findChild<QPushButton *>("btnAutoSort")->click();
    QVERIFY(!notified.isEmpty());
    QCOMPARE(published.count(), 1);
    const auto &points = session.current().curves.first().points;
    QCOMPARE(points.size(), 3);
    QCOMPARE(points[0].concentration.toDouble(), 1.0);
    QCOMPARE(points[0].response.toDouble(), 3.0);
    QCOMPARE(points[2].concentration.toDouble(), 3.0);
    QCOMPARE(points[2].response.toDouble(), 7.0);
  }
  void openingDraftDoesNotTruncatePointValues() {
    auto input = fixture();
    const auto maxPoints = int(calibfit::ItemLimits::max_points);
    for (int i = 0; i <= maxPoints; ++i)
      input.curves[0].points.append({double(i), double(i * 2)});
    QVERIFY(ItemEditSession::instance().create(input));
    QToolButton button;
    CalibPageWgt page;
    page.bindButton(QStringLiteral("Calib"), &button);
    page.onEnter(EItem);
    bool saveAvailable = true;
    auto answer = answerPrompt(QMessageBox::Cancel, nullptr, &saveAvailable);
    QVERIFY(!page.onLeave(ETest));
    QVERIFY(!saveAvailable);
    const auto &points =
        ItemEditSession::instance().current().curves.first().points;
    QCOMPARE(points.size(), maxPoints + 1);
    QCOMPARE(points.last().concentration.toDouble(), double(maxPoints));
    QCOMPARE(points.last().response.toDouble(), double(maxPoints * 2));
  }
  void leaveSavesUnfittedCurveWithPartialBinding() {
    auto input = fixture();
    input.name = input.code = QStringLiteral("LeaveDraft");
    input.bindings.append({input.subItems.first().id,
                           input.sampleTypes.first().id,
                           input.curves.first().id, 0});
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(EItem);
    bool saveAvailable = false;
    auto answer = answerPrompt(QMessageBox::Save, nullptr, &saveAvailable);
    QVERIFY(page.onLeave(ETest));
    QVERIFY(saveAvailable);
    QVERIFY(!session.isDirty());
    QVERIFY(!session.current().curves.first().coefficients.has_value());
    QCOMPARE(session.current().bindings.size(), 1);
    QVERIFY(!session.current().bindings.first().rangeProfileId);
  }
  void fittedDraftWithTurningDomainCanBeSavedAndRepaired_data() {
    QTest::addColumn<bool>("leaving");
    QTest::newRow("direct-save") << false;
    QTest::newRow("leave-save") << true;
  }
  void fittedDraftWithTurningDomainCanBeSavedAndRepaired() {
    QFETCH(bool, leaving);
    auto input = fixture();
    input.name = input.code =
        leaving ? QStringLiteral("CurveLeave") : QStringLiteral("CurveSave");
    input.batchNumber = QStringLiteral("ui");
    input.subItems.first().name = QStringLiteral("Test");
    auto &curve = input.curves.first();
    curve.method = qint64(calibfit::FittingAlgo::Poly);
    curve.lineMin = 0;
    curve.lineMax = 4;
    curve.points = {{2, 1}, {3, 4}, {4, 9}};
    calibfit::Coefficients coefficients{};
    coefficients.degree = 2;
    coefficients.segment_count = 1;
    coefficients.coeff_count = 3;
    coefficients.segments[0].x0 = 2;
    coefficients.segments[0].coeffs[0] = 1;
    coefficients.segments[0].coeffs[1] = 2;
    coefficients.segments[0].coeffs[2] = 1; // y = (x - 1)^2
    curve.coefficients = coefficients;
    auto expectedCurve = curve;
    input.bindings.append({input.subItems.first().id,
                           input.sampleTypes.first().id, curve.id,
                           input.rangeProfiles.first().id});
    auto &session = ItemEditSession::instance();
    QString error;
    QVERIFY2(session.create(input, &error), qPrintable(error));
    CalibPageWgt page;
    page.onEnter(EItem);
    QString prompt;
    bool saveAvailable = false;
    {
      auto answer =
          answerPrompt(leaving ? QMessageBox::Save : QMessageBox::Cancel,
                       &prompt, &saveAvailable);
      const bool saved = leaving ? page.onLeave(ETest) : page.save();
      QVERIFY2(saved, qPrintable(prompt));
    }
    if (leaving)
      QVERIFY(saveAvailable);
    else
      QVERIFY(prompt.isEmpty());
    QVERIFY(!session.isDirty());
    const auto id = session.current().id;
    QVERIFY(id > 0);
    session.clear();
    QVERIFY2(session.open(id, &error), qPrintable(error));
    expectedCurve.id = session.current().curves.first().id;
    QVERIFY(session.current().curves.first() == expectedCurve);
    page.onEnter(EItem);
    auto *minimum = page.findChild<QDoubleSpinBox *>("sbxLineMin");
    auto *maximum = page.findChild<QDoubleSpinBox *>("sbxLineMax");
    QVERIFY(minimum && maximum);
    QCOMPARE(minimum->value(), 0.0);
    QCOMPARE(maximum->value(), 4.0);
    QByteArray qr = "unchanged", card = "unchanged";
    QVERIFY(!ItemPackageCodec::encodeQr(session.current(), qr, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(qr, QByteArray("unchanged"));
    QVERIFY(
        !ItemPackageCodec::encodeCard(session.current(), 4000, card, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(card, QByteArray("unchanged"));
    // Repair only the declared range; preserve the existing fitted state.
    minimum->setValue(2);
    QVERIFY(session.isDirty());
    prompt.clear();
    {
      auto answer = answerPrompt(QMessageBox::Cancel, &prompt);
      QVERIFY2(page.save(), qPrintable(prompt));
    }
    QVERIFY(prompt.isEmpty());
    QVERIFY(!session.isDirty());
    expectedCurve.lineMin = 2;
    QVERIFY(session.current().curves.first() == expectedCurve);
    QVERIFY2(ItemPackageCodec::encodeQr(session.current(), qr, &error),
             qPrintable(error));
    QVERIFY2(
        ItemPackageCodec::encodeCard(session.current(), 4000, card, &error),
        qPrintable(error));
  }
  void invalidPointCanContinueOrDiscardWithoutSaving() {
    auto input = fixture();
    input.name = input.code = QStringLiteral("InvalidRow");
    input.curves[0].points = {{1, 3}};
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    QVERIFY(session.commit());
    const auto original = session.current();
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    pasteCalibrationRows(table, QStringLiteral("3\tbad"), 2);
    QVERIFY(page.isChangeData());
    QVERIFY(session.isDirty());
    const auto partial = session.current();
    QCOMPARE(partial.curves[0].points.size(), 3);
    QVERIFY(partial.curves[0].points[1].empty());
    QCOMPARE(partial.curves[0].points[2].concentration.toDouble(), 3.0);
    QVERIFY(partial.curves[0].points[2].response.isNull());
    QString error;
    bool saveAvailable = true;
    {
      auto answer = answerPrompt(QMessageBox::Cancel, &error, &saveAvailable);
      QVERIFY(!page.onLeave(ETest));
    }
    QVERIFY(!saveAvailable);
    QCOMPARE(error, QStringLiteral("第3行反应度无效。"));
    QCOMPARE(table->currentIndex(), table->model()->index(2, 1));
    QCOMPARE(table->model()->data(table->model()->index(2, 0)).toString(),
             QStringLiteral("3"));
    QVERIFY(session.current() == partial);
    {
      auto answer = answerPrompt(QMessageBox::Discard);
      QVERIFY(page.onLeave(ETest));
    }
    QVERIFY(session.current() == original);
    QVERIFY(!session.isDirty());
    QVERIFY(!page.isChangeData());
    QVERIFY(
        table->model()->data(table->model()->index(2, 0)).toString().isEmpty());
  }
  void toolbarSaveCommitsActiveCalibrationEditor() {
    auto input = fixture();
    input.name = input.code = QStringLiteral("ActiveEdit");
    input.curves[0].points = {{1, 3}};
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(EItem);
    page.show();
    page.activateWindow();
    QCoreApplication::processEvents();
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    const auto cell = table->model()->index(0, 1);
    table->setCurrentIndex(cell);
    table->edit(cell);
    auto *editor = table->findChild<QDoubleSpinBox *>();
    QVERIFY(editor);
    editor->setFocus();
    QTRY_VERIFY(editor->hasFocus());
    editor->setValue(7);
    QVERIFY(page.save());
    QVERIFY(!session.isDirty());
    QCOMPARE(session.current().curves.first().points.first().response.toDouble(), 7.0);
  }
  void restoringOriginalPointsLeavesWithoutSavePrompt() {
    auto input = fixture();
    input.name = input.code = QStringLiteral("PointNoop");
    input.curves[0].points = {{1, 3}};
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    QVERIFY(session.commit());
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableViewCalib");
    pasteCalibrationRows(table, QStringLiteral("9\t3"));
    QVERIFY(session.isDirty());
    pasteCalibrationRows(table, QStringLiteral("1\t3"));
    QVERIFY(!session.isDirty());
    QString prompt;
    auto answer = answerPrompt(QMessageBox::Cancel, &prompt);
    QVERIFY(page.onLeave(ETest));
    QVERIFY(prompt.isEmpty());
    QVERIFY(!page.isChangeData());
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
  void standardFiveParameterLogisticFitsFromTheUi() {
    auto input = fixture();
    const double concentrations[] = {1, 2, 4, 8, 16, 32, 64, 128};
    for (double x : concentrations)
      input.curves[0].points.append(
          {x, 4.0 + 150.0 / std::pow(1.0 + std::pow(x / 20.0, 1.3), .7)});
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(input));
    CalibPageWgt page;
    page.onEnter(EItem);
    auto *algorithms = page.findChild<QComboBox *>("cbbFittingAlgo");
    QVERIFY(algorithms);
    const int logistic5P =
        algorithms->findText(QCoreApplication::translate("CalibPageWgt",
                                                        "8.逻辑斯蒂5参数"));
    QVERIFY(logistic5P >= 0);
    algorithms->setCurrentIndex(logistic5P);
    QString failureMessage;
    const auto prompt = answerPrompt(QMessageBox::Ok, &failureMessage);
    page.findChild<QPushButton *>("btnFitting")->click();
    QVERIFY2(failureMessage.isEmpty(), qPrintable(failureMessage));
    const auto &curve = session.current().curves.first();
    QCOMPARE(curve.method, qint64(calibfit::FittingAlgo::Logist5P));
    QCOMPARE(curve.method, qint64(8));
    QVERIFY(curve.coefficients.has_value());
    QCOMPARE(curve.coefficients->scalar_count, std::uint8_t(5));
    calibfit::PcModelAdapter fitted;
    QVERIFY(fitted.create(calibfit::FittingAlgo::Logist5P,
                          *curve.coefficients));
    const double responseSpan =
        input.curves[0].points.first().response.toDouble() -
        input.curves[0].points.last().response.toDouble();
    for (const auto &point : input.curves[0].points)
      QVERIFY(std::fabs(fitted.forward(point.concentration.toDouble()) - point.response.toDouble()) <
              1e-4 * responseSpan);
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
    dialog.findChild<QPushButton *>("btnAddProfile")->click();
    dialog.reject();
    QVERIFY(input == original);
  }
  void referenceRangeRenamePreservesIdentityAndBinding() {
    auto input = fixture();
    const auto profileId = input.rangeProfiles.first().id;
    input.bindings.append({input.subItems.first().id,
                           input.sampleTypes.first().id, 0, profileId});
    CalibrationConfigDlg dialog(input);
    auto *list = dialog.findChild<QListWidget *>("referenceRangeLibrary");
    auto *rename = dialog.findChild<QPushButton *>("btnRenameProfile");
    auto *combo = qobject_cast<QComboBox *>(
        dialog.findChild<QTableWidget *>("bindingMatrix")->cellWidget(0, 3));
    QVERIFY(list && rename && combo);
    QVERIFY(!dialog.findChild<QLineEdit *>("editProfileName"));
    auto changeName = [&](const QString &name, bool accept) {
      bool opened = false;
      QTimer timer;
      connect(&timer, &QTimer::timeout, &dialog, [&] {
        auto *modal = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        if (!modal)
          return;
        timer.stop();
        opened = true;
        modal->setTextValue(name);
        if (accept)
          modal->accept();
        else
          modal->reject();
      });
      timer.start(0);
      rename->click();
      return opened;
    };
    QVERIFY(changeName(QStringLiteral("  Renamed  "), true));
    QCOMPARE(list->currentItem()->text(), QStringLiteral("Renamed"));
    QCOMPARE(combo->currentText(), QStringLiteral("Renamed"));
    QCOMPARE(combo->currentData().toLongLong(), profileId);
    QVERIFY(changeName(QStringLiteral("Cancelled"), false));
    QVERIFY(changeName(QStringLiteral("   "), true));
    QCOMPARE(list->currentItem()->text(), QStringLiteral("Renamed"));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(dialog.document().rangeProfiles.first().name, QStringLiteral("Renamed"));
    QCOMPARE(dialog.document().rangeProfiles.first().id, profileId);
    QCOMPARE(dialog.document().bindings.first().rangeProfileId, profileId);
    QVERIFY(dialog.document().rangeProfiles.first().ranges ==
            input.rangeProfiles.first().ranges);
  }
  void normalRangeIndicatorKeepsBlackCheckWhenSelected() {
    CalibrationConfigDlg dialog(fixture());
    auto *table = dialog.findChild<QTableWidget *>("rangeRows");
    QVERIFY(table);
    dialog.findChild<QTabWidget *>("tabs")->setCurrentWidget(
        dialog.findChild<QWidget *>("tabRanges"));
    dialog.show();
    table->ensurePolished();
    auto render = [&](bool selected, bool checked) {
      QImage image(14, 14, QImage::Format_ARGB32_Premultiplied);
      image.fill(Qt::transparent);
      QPainter painter(&image);
      QStyleOptionViewItem option;
      option.initFrom(table);
      option.widget = table;
      option.rect = image.rect();
      option.state = QStyle::State_Enabled |
                     (checked ? QStyle::State_On : QStyle::State_Off);
      if (selected)
        option.state |= QStyle::State_Selected;
      table->style()->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck,
                                    &option, &painter, table);
      painter.end();
      return image;
    };
    const auto checked = render(false, true);
    const auto unchecked = render(false, false);
    QVERIFY(checked == render(true, true));
    QVERIFY(unchecked == render(true, false));
    bool blackCheck = false;
    for (int y = 2; y < 12; ++y)
      for (int x = 2; x < 12; ++x)
        if (checked.pixelColor(x, y).lightness() < 64 &&
            unchecked.pixelColor(x, y).lightness() > 200)
          blackCheck = true;
    QVERIFY(blackCheck);
    constexpr int normalColumn = 4;
    table->item(1, normalColumn)->setCheckState(Qt::Checked);
    table->selectRow(0);
    table->selectRow(1);
    QVERIFY(table->item(1, normalColumn)->flags().testFlag(Qt::ItemIsEnabled));
    QCOMPARE(table->item(0, normalColumn)->checkState(), Qt::Checked);
    QCOMPARE(table->item(1, normalColumn)->checkState(), Qt::Checked);
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QVERIFY(dialog.document().rangeProfiles.first().ranges[0].isNormal);
    QVERIFY(dialog.document().rangeProfiles.first().ranges[1].isNormal);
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
  void calibrationFactorDefaultsToOneAndCommitsAnActiveSpinBox() {
    const auto input = fixture();
    CalibrationConfigDlg dialog(input);
    auto *table = dialog.findChild<QTableWidget *>("bindingMatrix");
    QVERIFY(table);
    QCOMPARE(table->columnCount(), 5);
    QCOMPARE(table->horizontalHeaderItem(4)->text(), QStringLiteral("校准系数"));
    auto *factor = table->item(0, 4);
    QVERIFY(factor);
    QCOMPARE(factor->data(Qt::EditRole).toDouble(), 1.0);
    QVERIFY(!table->findChild<QDoubleSpinBox *>());

    dialog.show();
    dialog.activateWindow();
    table->setCurrentCell(0, 4);
    table->editItem(factor);
    auto *editor = table->findChild<QDoubleSpinBox *>();
    QVERIFY(editor);
    QCOMPARE(editor->value(), 1.0);
    editor->setFocus();
    QTRY_VERIFY(editor->hasFocus());
    editor->setValue(1.25);
    auto answer = answerPrompt(QMessageBox::Ok);
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QVERIFY(input.bindings.isEmpty());
    QCOMPARE(dialog.document().bindings.size(), 1);

    CalibrationConfigDlg reopened(dialog.document());
    auto *reopenedTable = reopened.findChild<QTableWidget *>("bindingMatrix");
    QCOMPARE(reopenedTable->item(0, 4)->data(Qt::EditRole).toDouble(), 1.25);
  }
  void unchangedCalibrationFactorKeepsItsStoredPrecision_data() {
    QTest::addColumn<double>("factor");
    QTest::newRow("high-precision") << 1.2345678901234567;
    QTest::newRow("small-positive") << 0.00000001;
  }
  void unchangedCalibrationFactorKeepsItsStoredPrecision() {
    QFETCH(double, factor);
    auto input = fixture();
    input.bindings.append({input.subItems.first().id,
                           input.sampleTypes.first().id, 0, 0, factor});
    CalibrationConfigDlg dialog(input);
    dialog.show();
    dialog.activateWindow();
    auto *table = dialog.findChild<QTableWidget *>("bindingMatrix");
    auto *item = table->item(0, 4);
    table->setCurrentItem(item);
    table->editItem(item);
    auto *editor = table->findChild<QDoubleSpinBox *>();
    QVERIFY(editor);
    editor->setFocus();
    QTRY_VERIFY(editor->hasFocus());
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(dialog.document().bindings.first().calibrationFactor, factor);
    auto *delegate = qobject_cast<QStyledItemDelegate *>(
        table->itemDelegateForColumn(4));
    QVERIFY(delegate);
    const auto display = delegate->displayText(item->data(Qt::EditRole),
                                               QLocale::c());
    QVERIFY(QLocale::c().toDouble(display) > 0.0);
  }
  void configurationIgnoresUnrelatedProjectTextCapacity() {
    auto input = fixture();
    input.name = QStringLiteral("长").repeated(31);
    input.curves.first().name.clear();
    CalibrationConfigDlg dialog(input);
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(dialog.document().name, input.name);
    QVERIFY(dialog.document().curves.first().name.isEmpty());
  }
  void configurationLabelCapacityAndErrorFocus_data() {
    QTest::addColumn<QString>("label");
    QTest::addColumn<bool>("accepted");
    QTest::newRow("chinese-120") << QStringLiteral("标").repeated(120) << true;
    QTest::newRow("chinese-121") << QStringLiteral("标").repeated(121) << false;
    QTest::newRow("supplementary-120")
        << QStringLiteral("𠀀").repeated(120) << true;
    QTest::newRow("supplementary-121")
        << QStringLiteral("𠀀").repeated(121) << false;
    QTest::newRow("multiline") << QStringLiteral("正常范围\n请结合临床结果")
                               << true;
  }
  void configurationLabelCapacityAndErrorFocus() {
    QFETCH(QString, label);
    QFETCH(bool, accepted);
    CalibrationConfigDlg dialog(fixture());
    auto *table = dialog.findChild<QTableWidget *>("rangeRows");
    constexpr int labelColumn = 3;
    bool edited = false;
    {
      QTimer timer;
      connect(&timer, &QTimer::timeout, &dialog, [&] {
        auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!modal)
          return;
        timer.stop();
        if (auto *inputDialog = qobject_cast<QInputDialog *>(modal)) {
          if (auto *editor = inputDialog->findChild<QPlainTextEdit *>()) {
            editor->setPlainText(label);
            edited = true;
            inputDialog->accept();
            return;
          }
        }
        modal->reject();
      });
      timer.start(0);
      table->itemActivated(table->item(2, labelColumn));
    }
    QVERIFY(edited);
    QString error;
    auto answer = answerPrompt(QMessageBox::Ok, &error);
    dialog.accept();
    QCOMPARE(dialog.result(),
             int(accepted ? QDialog::Accepted : QDialog::Rejected));
    if (accepted) {
      QVERIFY(error.isEmpty());
      QCOMPARE(dialog.document().rangeProfiles.first().ranges[2].label, label);
    } else {
      QVERIFY2(error.contains(QStringLiteral("超出1个字符")), qPrintable(error));
      QCOMPARE(
          dialog.findChild<QTabWidget *>("tabs")->currentWidget()->objectName(),
          QStringLiteral("tabRanges"));
      QCOMPARE(table->currentRow(), 2);
      QCOMPARE(table->currentColumn(), labelColumn);
    }
    QCOMPARE(table->item(2, labelColumn)->text(), label);
  }
  void referenceRangeDecimalsRoundTripWithoutExtraDigits() {
    auto input = fixture();
    input.rangeProfiles.first().ranges = {
        {1e-8, 0.111}, {1.1, 2.3}, {2.3, 12.345678901234567}};
    CalibrationConfigDlg dialog(input);
    auto *table = dialog.findChild<QTableWidget *>("rangeRows");
    QVERIFY(table);
    QCOMPARE(table->item(0, 2)->text(), QStringLiteral("0.111"));
    QCOMPARE(table->item(1, 1)->text(), QStringLiteral("1.1"));
    QCOMPARE(table->item(1, 2)->text(), QStringLiteral("2.3"));

    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QVERIFY(dialog.document().rangeProfiles == input.rangeProfiles);
  }
  void addedReferenceRangeKeepsDecimalBounds() {
    auto input = fixture();
    input.rangeProfiles.first().ranges = {{0.111, 1.12}};
    CalibrationConfigDlg dialog(input);
    auto *table = dialog.findChild<QTableWidget *>("rangeRows");
    auto *add = dialog.findChild<QPushButton *>("btnAddRow");
    QVERIFY(table && add);
    add->click();
    QCOMPARE(table->rowCount(), 2);
    QCOMPARE(table->item(1, 1)->text(), QStringLiteral("1.12"));
    QCOMPARE(table->item(1, 2)->text(), QStringLiteral("11.12"));
  }
  void configurationAcceptCommitsActiveRangeEditor() {
    auto input = fixture();
    input.rangeProfiles.first().ranges.first().minValue = 1.1;
    CalibrationConfigDlg dialog(input);
    dialog.show();
    dialog.activateWindow();
    QCoreApplication::processEvents();
    auto *tabs = dialog.findChild<QTabWidget *>("tabs");
    tabs->setCurrentWidget(dialog.findChild<QWidget *>("tabRanges"));
    auto *table = dialog.findChild<QTableWidget *>("rangeRows");
    constexpr int minColumn = 1;
    table->setCurrentCell(0, minColumn);
    table->editItem(table->item(0, minColumn));
    auto *editor = table->findChild<QLineEdit *>();
    QVERIFY(editor);
    QCOMPARE(editor->text(), QStringLiteral("1.1"));
    editor->setFocus();
    QTRY_VERIFY(editor->hasFocus());
    editor->setText(QStringLiteral("-1.25"));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(dialog.document().rangeProfiles.first().ranges.first().minValue,
             -1.25);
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
