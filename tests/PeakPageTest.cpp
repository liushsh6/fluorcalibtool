#include <QtTest>
#include <QDir>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QTableView>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTranslator>
#include <QLabel>
#include "database/po/RangePo.h"
#include "database/po/SampTypePo.h"
#include "database/po/FittPointPo.h"
#include "widgets/page/MeasPageWgt.h"
#include <QTimer>
#include <QAreaSeries>
#include <QChartView>
#include <memory>
#include "app/MainWindow.h"
#include "middle/service/DataSrv.h"
#include "public/settings/DbgCfg.h"
#include "public/settings/LogCfg.h"
#include "public/settings/SysCfg.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/page/ItemPageWgt.h"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/widget/RawDataChartView.h"
#include "widgets/widget/StripRangeWgt.h"
#include "public/widgets/FormulaCfgWgt.h"

class PeakPageTest : public QObject {
  Q_OBJECT
  std::unique_ptr<QTemporaryDir> m_directory;
  int m_serial = 0;
  ItemPtr fixture(int count) {
    NewItemDlg creator;
    const auto code = QString("P%1").arg(++m_serial);
    creator.findChild<QLineEdit *>("letName")->setText(code);
    creator.findChild<QLineEdit *>("letCode")->setText(code);
    creator.findChild<QLineEdit *>("letBatch")->setText(code);
    creator.findChild<QSpinBox *>("sbxColle")->setValue(600);
    auto item = creator.getData();
    item->m_serialNumber = m_serial;
    item->m_isToTop = item->m_isToBottom = false;
    const std::array<unsigned, 4> starts{{400, 100, 250, 0}};
    const std::array<unsigned, 4> ends{{500, 180, 320, 80}};
    for (int i = 0; i < count; ++i) {
      if (i >= item->m_peakPtrVect.size()) {
        auto peak = QSharedPointer<PeakPo>::create();
        peak->m_id = -1; peak->m_itemPtr = item;
        item->m_peakPtrVect.append(peak);
      }
      auto &peak = item->m_peakPtrVect[i];
      peak->m_peakType = static_cast<PeakType>(i);
      peak->m_startPos = starts[i]; peak->m_endPos = ends[i]; peak->m_number = 21;
    }
    item->m_subItemPtrVect[0]->m_name = QStringLiteral("Joint");
    // Simulate a saved legacy X1/X2 formula with an unused X4 parameter.
    item->m_subItemPtrVect[0]->m_p1 = PeakType::PT_C;
    item->m_subItemPtrVect[0]->m_p2 = PeakType::PT_T1;
    item->m_subItemPtrVect[0]->m_p3 = PeakType::PT_T3;
    DataSrv::instance().model()->pushBack(item);
    for (int r = 0; r < DataSrv::instance().model()->rowCount(); ++r) {
      if (DataSrv::instance().model()->atRow(r)->m_code == code) {
        DataSrv::instance().setSelectRow(r);
        return DataSrv::instance().itemPtr();
      }
    }
    return {};
  }
  void bindPage(IPageWidget &page) {
    auto *button = new QToolButton(&page);
    button->hide();
    page.bindButton("test", button);
  }
  void prepareDebug() {
    DbgCfg config;
    cfg::App::instance().read(config);
    config.m_pointCount = 600;
    config.m_pos1Vect = {400, 100, 250, 0};
    config.m_pos2Vect = {500, 180, 320, 80};
    config.m_numberVect = {21, 21, 21, 21};
    config.m_formulaTypeVect = {0}; config.m_formulaP1Vect = {0};
    config.m_formulaP2Vect = {1}; config.m_formulaP3Vect = {3};
    cfg::App::instance().write(config);
  }
private slots:
  void initTestCase() {
    m_directory.reset(new QTemporaryDir);
    QVERIFY(m_directory->isValid());
    qputenv("XDG_DATA_HOME", m_directory->path().toUtf8());
    qputenv("XDG_CONFIG_HOME", m_directory->path().toUtf8());
    QCoreApplication::setOrganizationName("FluorPeakTests");
    QCoreApplication::setApplicationName("PeakPageTest");
    // Avoid legacy file migration from the user's working directory.
    QVERIFY(QDir::setCurrent(m_directory->path()));
    cfg::App::instance().setFileName(m_directory->path() + "/config.ini");
    cfg::App::instance().createSettings<SysCfg>("System");
    cfg::App::instance().createSettings<DbgCfg>("Debug");
    cfg::App::instance().createSettings<LogCfg>("Logger");
    // Use a temporary database directly on every OS, including Windows where
    // XDG_DATA_HOME does not override Qt's AppLocalDataLocation.
    qx::QxSqlDatabase::getSingleton()->setDriverName("QSQLITE");
    qx::QxSqlDatabase::getSingleton()->setDatabaseName(m_directory->path() + "/database.db");
    QVERIFY(!qx::dao::create_table<ItemPo>().isValid());
    QVERIFY(!qx::dao::create_table<SubItemPo>().isValid());
    QVERIFY(!qx::dao::create_table<SampTypePo>().isValid());
    QVERIFY(!qx::dao::create_table<PeakPo>().isValid());
    QVERIFY(!qx::dao::create_table<RangePo>().isValid());
    QVERIFY(!qx::dao::create_table<FittingPo>().isValid());
    QVERIFY(!qx::dao::create_table<RawDataPo>().isValid());
    QVERIFY(!qx::dao::create_table<FittPointPo>().isValid());
  }
  void loadedRowsFollowPeakIds() {
    auto item = fixture(2); QVERIFY(item);
    std::swap(item->m_peakPtrVect[0], item->m_peakPtrVect[1]);
    ItemPageWgt page; bindPage(page);
    page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableView"); QVERIFY(table);
    QCOMPARE(table->model()->headerData(0, Qt::Vertical).toString(), QString("C"));
    QCOMPARE(table->model()->index(0, 0).data().toUInt(), 400u);
    table->model()->setData(table->model()->index(0, 0), 410);
    QCOMPARE(item->m_peakPtrVect[0]->m_startPos, 410u);
    QCOMPARE(item->m_peakPtrVect[1]->m_startPos, 100u);
    QCOMPARE(int(item->m_subItemPtrVect[0]->m_p1), 0);
    QCOMPARE(int(item->m_subItemPtrVect[0]->m_p2), 1);
    QCOMPARE(page.findChild<QTabWidget *>("tabWidget")->tabText(0), QString("Joint"));
  }
  void peakCountChangeKeepsOriginalFormulaParameters() {
    auto item = fixture(4); QVERIFY(item);
    item->m_subItemPtrVect[0]->m_p1 = PeakType::PT_T3;
    item->m_subItemPtrVect[0]->m_formulaType = FormulaType::P1Only;
    ItemPageWgt page; bindPage(page); page.onEnter(EItem);
    page.findChild<QComboBox *>("cbbPeakSize")->setCurrentIndex(0);
    QCOMPARE(item->m_peakPtrVect.size(), 2);
    QCOMPARE(item->m_subItemPtrVect.size(), 1);
    auto *formula = page.findChild<FormulaCfgWgt *>(); QVERIFY(formula);
    PeakType p1, p2, p3; FormulaType type;
    formula->getValue(p1, p2, p3, type);
    QCOMPARE(int(p1), 3); QCOMPARE(int(p2), 1); QCOMPARE(int(p3), 3);
    QCOMPARE(type, FormulaType::P1Only);
    QCOMPARE(int(item->m_subItemPtrVect[0]->m_p1), 3);
  }
  void stripDragSynchronizesProjectPeakTable() {
    const ItemPtr item = fixture(4); QVERIFY(item);
    ItemPageWgt page; bindPage(page); page.onEnter(EItem);
    auto *table = page.findChild<QTableView *>("tableView"); QVERIFY(table);
    QSignalSpy tableChanged(table->model(), &QAbstractItemModel::dataChanged);
    QSignalSpy rangeChanged(&page, &ItemPageWgt::peakRangesChanged);
    QVERIFY(tableChanged.isValid() && rangeChanged.isValid());

    StripRangeWgt strip;
    strip.resize(840, 96);
    auto syncStrip = [&]() {
      QVector<StripRangeWgt::Range> ranges;
      for (const PeakPtr &peak : item->m_peakPtrVect)
        ranges.append({int(peak->m_startPos), int(peak->m_endPos)});
      strip.setData(600, ranges);
    };
    connect(&strip, &StripRangeWgt::rangeEdited, &page,
            [&page](int index, int start, int end) {
              QVERIFY(page.setPeakRange(index, start, end));
            });
    connect(&page, &ItemPageWgt::peakRangesChanged, &strip, syncStrip);
    syncStrip();
    strip.setEditable(true);
    strip.show();
    QCoreApplication::processEvents();
    // C: [400, 500] of 600, mapped to x=513..629 on a 840px widget.
    QTest::mousePress(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(571, 52));
    QTest::mouseMove(&strip, QPoint(641, 52));
    QTest::mouseRelease(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(641, 52));
    QCOMPARE(item->m_peakPtrVect[0]->m_startPos, 460u);
    QCOMPARE(item->m_peakPtrVect[0]->m_endPos, 560u);
    QCOMPARE(table->model()->index(0, 0).data(Qt::EditRole).toInt(), 460);
    QCOMPARE(table->model()->index(0, 1).data(Qt::EditRole).toInt(), 560);
    QVERIFY(tableChanged.count() >= 2);
    QVERIFY(rangeChanged.count() >= 1);

    // Resize the left handle and verify the start only follows the drag.
    QTest::mousePress(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(583, 52));
    QTest::mouseMove(&strip, QPoint(606, 52));
    QTest::mouseRelease(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(606, 52));
    QCOMPARE(item->m_peakPtrVect[0]->m_startPos, 480u);
    QCOMPARE(item->m_peakPtrVect[0]->m_endPos, 560u);
    QCOMPARE(table->model()->index(0, 0).data(Qt::EditRole).toInt(), 480);
    QVERIFY(tableChanged.count() >= 3);

    // Move the right handle independently: the end changes, start stays.
    QTest::mousePress(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(699, 52));
    QTest::mouseMove(&strip, QPoint(676, 52));
    QTest::mouseRelease(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(676, 52));
    QCOMPARE(item->m_peakPtrVect[0]->m_startPos, 480u);
    QCOMPARE(item->m_peakPtrVect[0]->m_endPos, 540u);
    QCOMPARE(table->model()->index(0, 1).data(Qt::EditRole).toInt(), 540);
    QVERIFY(tableChanged.count() >= 4);
  }

  void stripDragSynchronizesDebugPeakTable() {
    prepareDebug();
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    auto *table = page.findChild<QTableView *>("tableViewPeak"); QVERIFY(table);
    QSignalSpy tableChanged(table->model(), &QAbstractItemModel::dataChanged);
    QSignalSpy rangeChanged(&page, &DebugPageWgt::peakRangesChanged);
    QVERIFY(tableChanged.isValid() && rangeChanged.isValid());

    StripRangeWgt strip;
    strip.resize(840, 96);
    auto syncStrip = [&]() {
      QVector<StripRangeWgt::Range> ranges;
      for (const PeakPtr &peak : page.peakRanges())
        ranges.append({int(peak->m_startPos), int(peak->m_endPos)});
      strip.setData(page.pointCount(), ranges);
    };
    connect(&strip, &StripRangeWgt::rangeEdited, &page,
            [&page](int index, int start, int end) {
              QVERIFY(page.setPeakRange(index, start, end));
            });
    connect(&page, &DebugPageWgt::peakRangesChanged, &strip, syncStrip);
    syncStrip();
    strip.setEditable(true);
    strip.show();
    QCoreApplication::processEvents();
    QTest::mousePress(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(571, 52));
    QTest::mouseMove(&strip, QPoint(641, 52));
    QTest::mouseRelease(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(641, 52));
    QCOMPARE(page.peakRanges()[0]->m_startPos, 460u);
    QCOMPARE(page.peakRanges()[0]->m_endPos, 560u);
    QCOMPARE(table->model()->index(0, 0).data(Qt::EditRole).toInt(), 460);
    QCOMPARE(table->model()->index(0, 1).data(Qt::EditRole).toInt(), 560);
    QVERIFY(tableChanged.count() >= 2);
    QVERIFY(rangeChanged.count() >= 1);

    QTest::mousePress(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(699, 52));
    QTest::mouseMove(&strip, QPoint(676, 52));
    QTest::mouseRelease(&strip, Qt::LeftButton, Qt::NoModifier, QPoint(676, 52));
    QCOMPARE(page.peakRanges()[0]->m_startPos, 460u);
    QCOMPARE(page.peakRanges()[0]->m_endPos, 540u);
    QCOMPARE(table->model()->index(0, 1).data(Qt::EditRole).toInt(), 540);
    QVERIFY(tableChanged.count() >= 3);
  }
  void originalDefaultMappings() {
    SubItemPo item;
    QCOMPARE(int(item.m_p1), 0); QCOMPARE(int(item.m_p2), 1); QCOMPARE(int(item.m_p3), 2);
    QCOMPARE(item.m_formulaType, FormulaType::P1OverP2);
    DbgCfg config;
    cfg::App::instance().read(config);
    QCOMPARE(config.m_formulaP1Vect, std::vector<int>({0}));
    QCOMPARE(config.m_formulaP2Vect, std::vector<int>({1}));
    QCOMPARE(config.m_formulaP3Vect, std::vector<int>({2}));
  }
  void debugOriginalInlinePTableAndSavedMappings() {
    prepareDebug();
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    page.resize(1250, 750); page.show(); QCoreApplication::processEvents();
    auto *table = page.findChild<QTableView *>("tableViewFormula"); QVERIFY(table);
    QCOMPARE(table->model()->columnCount(), 4);
    QCOMPARE(table->model()->headerData(1, Qt::Horizontal).toString(), QString("P1"));
    QCOMPARE(table->model()->headerData(2, Qt::Horizontal).toString(), QString("P2"));
    QCOMPARE(table->model()->headerData(3, Qt::Horizontal).toString(), QString("P3"));
    for (int c = 0; c < 4; ++c) QVERIFY(!table->isColumnHidden(c));
    QCOMPARE(table->model()->index(0, 1).data().toInt(), 0);
    QCOMPARE(table->model()->index(0, 2).data().toInt(), 1);
    QCOMPARE(table->model()->index(0, 3).data().toInt(), 3);
    for (int expectedRows = 2; expectedRows <= 16; ++expectedRows) {
      table->clearSelection();
      QVERIFY(QMetaObject::invokeMethod(&page, "on_btnAddFormula_clicked", Qt::DirectConnection));
      QVERIFY(QApplication::activeModalWidget() == nullptr);
      QCOMPARE(table->model()->rowCount(), expectedRows);
      QCOMPARE(table->verticalHeader()->count(), expectedRows);
      QCOMPARE(table->model()->index(expectedRows - 1, 1).data().toInt(), 0);
      QCOMPARE(table->model()->index(expectedRows - 1, 2).data().toInt(), 1);
      QCOMPARE(table->model()->index(expectedRows - 1, 3).data().toInt(), 2);
    }
    table->model()->setData(table->model()->index(1, 0), int(FormulaType::P1PlusP2OverP3));
    table->model()->setData(table->model()->index(1, 1), int(PeakType::PT_T1));
    table->model()->setData(table->model()->index(1, 2), int(PeakType::PT_T2));
    table->model()->setData(table->model()->index(1, 3), int(PeakType::PT_C));
    table->setCurrentIndex(table->model()->index(0, 1));
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnEditFormula_clicked", Qt::DirectConnection));
    auto *editor = table->findChild<QComboBox *>(); QVERIFY(editor);
    QCOMPARE(editor->count(), 4);
    QCOMPARE(editor->itemText(0), QString("C")); QCOMPARE(editor->itemText(1), QString("T1"));
    table->setFocus();
    page.save();
    const auto &config = cfg::App::instance().read<DbgCfg>();
    QCOMPARE(config.m_formulaP1Vect.size(), size_t(16));
    QCOMPARE(config.m_formulaP1Vect[0], 0); QCOMPARE(config.m_formulaP2Vect[0], 1);
    QCOMPARE(config.m_formulaP3Vect[0], 3);
    QCOMPARE(config.m_formulaTypeVect[1], int(FormulaType::P1PlusP2OverP3));
    QCOMPARE(config.m_formulaP1Vect[1], 1); QCOMPARE(config.m_formulaP2Vect[1], 2);
    QCOMPARE(config.m_formulaP3Vect[1], 0);
    QVERIFY(page.grab().save(QDir::temp().filePath("peak-ct-debug.png")));
  }
  void chartUsesExplicitPeakIds() {
    auto item = fixture(4); QVERIFY(item);
    RawDataChartView chart; chart.resize(1000, 500); chart.show();
    chart.setPointCount(600); chart.setPeakVect(item->m_peakPtrVect); chart.setPeakAlgor(1);
    std::vector<uint16_t> signal(600, 0);
    for (auto pos : {280, 450, 40, 140}) signal[pos] = 30;
    SignalAnalyzer analyzer;
    PeakInfo peaks[] = {{PeakType::PT_T2, 250, 320, 21},
                        {PeakType::PT_C, 400, 500, 21},
                        {PeakType::PT_T3, 0, 80, 21},
                        {PeakType::PT_T1, 100, 180, 21}};
    analyzer.setPeakInfo(peaks, 4);
    QVERIFY(analyzer.findPeaksPos(signal.data(), signal.size()));
    QVERIFY(analyzer.calcPeaksResult(PeakAlgor::PCM_Area, false));
    chart.appendRawData(analyzer.analysis());
    QCoreApplication::processEvents();
    QVector<qreal> centers;
    for (auto *series : chart.findChild<QtCharts::QChartView *>()->chart()->series()) {
      if (auto *area = qobject_cast<QtCharts::QAreaSeries *>(series)) {
        const auto points = area->upperSeries()->pointsVector();
        QVERIFY(!points.isEmpty());
        centers.append((points.first().x() + points.last().x()) / 2);
      }
    }
    std::sort(centers.begin(), centers.end());
    QCOMPARE(centers, QVector<qreal>({40, 140, 280, 450}));
    QVERIFY(chart.grab().save(QDir::temp().filePath("peak-ct-chart.png")));
  }
  void measurementShowsConfiguredLinesOnly() {
    auto item = fixture(2); QVERIFY(item);
    MeasPageWgt page; bindPage(page); page.onEnter(ETest);
    auto *results = page.findChild<QTableView *>("tableViewResult");
    auto *stats = page.findChild<QTableView *>("tableViewStatis");
    QVERIFY(results && stats);
    QVERIFY(!results->isColumnHidden(3)); QVERIFY(!results->isColumnHidden(4));
    QVERIFY(results->isColumnHidden(5)); QVERIFY(results->isColumnHidden(6));
    QVERIFY(stats->isRowHidden(5)); QVERIFY(stats->isRowHidden(6));
    QVERIFY(results->model()->headerData(0, Qt::Horizontal).toString().contains("C/T1"));
  }
  void englishFormulaLabels() {
    QTranslator translator;
    QVERIFY(translator.load(":/Res/lan/en_US.qm"));
    qApp->installTranslator(&translator);
    FormulaCfgWgt widget;
    widget.setValue(PeakType::PT_T1, PeakType::PT_T2, PeakType::PT_C, FormulaType::P1PlusP2OverP3);
    QCOMPARE(widget.findChild<QComboBox *>("cbbFormulaType")->currentText(), QString("(P1 + P2) / P3"));
    QCOMPARE(widget.findChild<QLabel *>("label_4")->text(), QString("Amplitude formula:"));
    widget.resize(945, 72); widget.show(); QCoreApplication::processEvents();
    QVERIFY(widget.grab().save(QDir::temp().filePath("peak-ct-formula-en.png")));
    qApp->removeTranslator(&translator);
  }
  void cleanupTestCase() { qx::QxSqlDatabase::getSingleton()->getDatabase().close(); }
};
QTEST_MAIN(PeakPageTest)
#include "PeakPageTest.moc"
