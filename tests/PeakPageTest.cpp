#include <QtTest>
#include <QDir>
#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QDialog>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlQuery>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableView>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTranslator>
#include <QLabel>
#include <QtEndian>
#include "database/codec/Package.hpp"
#include "database/show/ItemInfoHtmlRenderer.h"
#include "database/po/RangePo.h"
#include "database/po/RangeProfilePo.h"
#include "database/po/SampTypePo.h"
#include "database/po/FittPointPo.h"
#include "database/po/BindingPo.h"
#include "widgets/page/MeasPageWgt.h"
#include <QTimer>
#include <QAreaSeries>
#include <QChartView>
#include <QValueAxis>
#include <memory>
#include "widgets/widget/MainWindow.h"
#include "middle/service/DataSrv.h"
#include "public/settings/DbgCfg.h"
#include "public/settings/LogCfg.h"
#include "public/settings/SysCfg.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/page/ItemPageWgt.h"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/chart/RawDataChartView.h"
#include "widgets/widget/StripRangeWgt.h"
#include "widgets/widget/SubItemWgt.h"
#include "widgets/widget/FormulaCfgWgt.h"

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
    const std::array<unsigned, 6> starts{{400, 100, 250, 0, 510, 330}};
    const std::array<unsigned, 6> ends{{500, 180, 320, 80, 590, 390}};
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
  using CsvRows = QVector<QStringList>;
  static CsvRows parseCsv(const QByteArray &bytes) {
    QString text = QString::fromUtf8(bytes);
    if (text.startsWith(QChar(0xfeff))) text.remove(0, 1);
    CsvRows rows;
    QStringList row;
    QString cell;
    bool quoted = false;
    for (int i = 0; i < text.size(); ++i) {
      const QChar ch = text[i];
      if (ch == '"') {
        if (quoted && i + 1 < text.size() && text[i + 1] == '"') {
          cell += '"'; ++i;
        } else {
          quoted = !quoted;
        }
      } else if (!quoted && ch == ',') {
        row << cell; cell.clear();
      } else if (!quoted && ch == '\n') {
        row << cell; rows << row; row.clear(); cell.clear();
      } else if (quoted || ch != '\r') {
        cell += ch;
      }
    }
    if (!cell.isEmpty() || !row.isEmpty()) rows << (row << cell);
    return rows;
  }
  static int csvSection(const CsvRows &rows, const QString &title,
                        int begin = 0, int end = -1) {
    if (end < 0) end = rows.size();
    for (int i = begin; i < end; ++i)
      if (rows[i] == QStringList{title}) return i;
    return -1;
  }
  static QByteArray signalFrame(uint16_t c, uint16_t t1,
                                uint16_t baseline = 20) {
    QByteArray frame(600 * 2, '\0');
    for (int i = 0; i < 600; ++i)
      qToBigEndian<uint16_t>(i == 450 ? c : i == 140 ? t1 : baseline,
          reinterpret_cast<uchar *>(frame.data()) + i * 2);
    return frame;
  }
  static RawDataPtr measurementRaw(const ItemPtr &item, int sample,
                                   int solution, const QByteArray &frame) {
    auto raw = QSharedPointer<RawDataPo>::create();
    raw->m_id = -1; raw->m_itemPtr = item;
    raw->m_sampTypePtr = item->m_sampTypePtrVect[sample];
    raw->m_solubIdx = solution;
    raw->m_rawData = QByteArray(4, '\0') + frame;
    return raw;
  }
  static QVector<FittingPtr> prepareCodecProfiles(const ItemPtr &item) {
    if (!item) return {};
    auto fit = QSharedPointer<FittingPo>::create();
    fit->m_id = -1;
    fit->m_name = QStringLiteral("Shared Curve");
    fit->m_itemPtr = item;
    calibfit::PcModelAdapter adapter;
    adapter.setDomain(0, 100);
    if (!adapter.fit(calibfit::FittingAlgo::Linear, {0, 10, 20}, {0, 5, 10}) ||
        !fit->fromCalibModel(adapter)) return {};
    item->m_fittingPtrVect.clear();
    item->m_fittingPtrVect.append(fit);
    item->m_bindingPtrVect.clear();
    for (const auto &sub : item->m_subItemPtrVect) {
      for (const auto &sample : item->m_sampTypePtrVect) {
        auto binding = QSharedPointer<BindingPo>::create();
        binding->m_id = -1;
        binding->m_itemPtr = item;
        binding->m_subItemPtr = sub;
        binding->m_sampTypePtr = sample;
        binding->m_fittingPtr = fit;
        binding->m_rangeProfilePtr = item->m_rangeProfilePtrVect.first();
        item->m_bindingPtrVect.append(binding);
      }
    }
    return {fit};
  }
private slots:
  void initTestCase() {
    m_directory.reset(new QTemporaryDir);
    QVERIFY(m_directory->isValid());
    qputenv("XDG_DATA_HOME", m_directory->path().toUtf8());
    qputenv("XDG_CONFIG_HOME", m_directory->path().toUtf8());
    QCoreApplication::setOrganizationName("FluorPeakTests");
    QCoreApplication::setApplicationName("PeakPageTest");
    // Keep test fixtures and exports inside the temporary directory.
    QVERIFY(QDir::setCurrent(m_directory->path()));
    cfg::App::instance().setFileName(m_directory->path() + "/config.ini");
    cfg::App::instance().createSettings<SysCfg>("System");
    cfg::App::instance().createSettings<DbgCfg>("Debug");
    cfg::App::instance().createSettings<LogCfg>("Logger");
    const auto defaults = cfg::App::instance().read<DbgCfg>();
    QCOMPARE(defaults.m_formulaP1Vect, std::vector<int>({0}));
    QCOMPARE(defaults.m_formulaP2Vect, std::vector<int>({1}));
    QCOMPARE(defaults.m_formulaP3Vect, std::vector<int>({2}));
    // Use a temporary database directly on every OS, including Windows where
    // XDG_DATA_HOME does not override Qt's AppLocalDataLocation.
    qx::QxSqlDatabase::getSingleton()->setDriverName("QSQLITE");
    qx::QxSqlDatabase::getSingleton()->setDatabaseName(m_directory->path() + "/database.db");
    QVERIFY(!qx::dao::create_table<ItemPo>().isValid());
    QVERIFY(!qx::dao::create_table<SubItemPo>().isValid());
    QVERIFY(!qx::dao::create_table<SampTypePo>().isValid());
    QVERIFY(!qx::dao::create_table<PeakPo>().isValid());
    QVERIFY(!qx::dao::create_table<RangeProfilePo>().isValid());
    QVERIFY(!qx::dao::create_table<RangePo>().isValid());
    QVERIFY(!qx::dao::create_table<FittingPo>().isValid());
    QVERIFY(!qx::dao::create_table<BindingPo>().isValid());
    QVERIFY(!qx::dao::create_table<RawDataPo>().isValid());
    QVERIFY(!qx::dao::create_table<FittPointPo>().isValid());
  }
  void newProjectsStartWithReusableRangeProfile() {
    for (int count : {1, 5}) {
      NewItemDlg creator;
      auto item = creator.getData(count);
      QCOMPARE(item->m_subItemPtrVect.size(), count);
      QCOMPARE(item->m_rangeProfilePtrVect.size(), 1);
      const auto rangeProfile = item->m_rangeProfilePtrVect.first();
      QCOMPARE(rangeProfile->m_rangePtrVect.size(), 6);
      QVERIFY(rangeProfile->m_rangePtrVect.first()->m_isNormal);
      item_io::QtPackage codec;
      item_io::ProtoMessage proto;
      QVERIFY(!codec.toProto(item, {}, proto));
      const auto curves = prepareCodecProfiles(item);
      QVERIFY(codec.toProto(item, curves, proto));
      QCOMPARE(proto.item().subitems_size(), count);
      QCOMPARE(proto.rangeprofiles_size(), 1);
      QCOMPARE(proto.rangeprofiles(0).ranges_size(), 6);
      for (int i = 0; i < count; ++i)
        QCOMPARE(proto.bindings(i).rangeprofileindex(), 0u);
    }
  }

  void addingProjectsDoesNotDuplicateReferenceRangeProfiles() {
    auto item = fixture(2); QVERIFY(item);
    ItemPageWgt page; bindPage(page); page.onEnter(EItem);
    auto *subCount = page.findChild<QComboBox *>("cbbSubItemSize");
    QVERIFY(subCount);
    const int before = item->m_rangeProfilePtrVect.size();
    QCOMPARE(before, 1);
    subCount->setCurrentIndex(4);
    QCOMPARE(item->m_subItemPtrVect.size(), 5);
    QCOMPARE(item->m_rangeProfilePtrVect.size(), before);
    auto *tabs = page.findChild<QTabWidget *>("tabWidget");
    QVERIFY(tabs);
    QVERIFY(!tabs->widget(4)->findChild<QTableView *>("tableVRange"));
    subCount->setCurrentIndex(3);
    subCount->setCurrentIndex(4);
    QCOMPARE(item->m_rangeProfilePtrVect.size(), before);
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
    page.resize(1250, 750); page.show(); QCoreApplication::processEvents();
    int visibleProjects = 0;
    for (auto *widget : page.findChildren<SubItemWgt *>())
      if (widget->isVisible()) ++visibleProjects;
    QCOMPARE(visibleProjects, 1);
  }
  void sampleListDeletesOnlySelectedRow() {
    auto item = fixture(4); QVERIFY(item);
    ItemPageWgt page; bindPage(page); page.onEnter(EItem);
    auto *list = page.findChild<QListView *>("listViewSamp");
    auto *add = page.findChild<QPushButton *>("btnAddSt");
    auto *remove = page.findChild<QPushButton *>("btnDelSt");
    QVERIFY(list && add && remove);
    QCOMPARE(add->text(), QStringLiteral("新增"));
    QCOMPARE(remove->text(), QStringLiteral("删除选中行"));
    const auto original = item->m_sampTypePtrVect.at(0);
    add->click();
    add->click();
    QCOMPARE(item->m_sampTypePtrVect.size(), 3);
    const auto second = item->m_sampTypePtrVect.at(1);
    const auto third = item->m_sampTypePtrVect.at(2);
    QCOMPARE(item->m_sampTypePtrVect.at(0)->m_sampType, SampType::WholeBlood);
    QCOMPARE(second->m_sampType, SampType::Serum);
    QCOMPARE(third->m_sampType, SampType::Plasma);

    list->clearSelection();
    QVERIFY(!remove->isEnabled());
    list->selectionModel()->setCurrentIndex(
        list->model()->index(0, 0),
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    remove->click();
    QCOMPARE(item->m_sampTypePtrVect.size(), 2);
    QVERIFY(item->m_sampTypePtrVect.at(0) == second);
    QVERIFY(item->m_sampTypePtrVect.at(1) == third);
    add->click();
    QCOMPARE(item->m_sampTypePtrVect.size(), 3);
    QVERIFY(item->m_sampTypePtrVect.last() != original);
    QCOMPARE(item->m_sampTypePtrVect.last()->m_sampType, SampType::WholeBlood);
  }

  void debugFormulaListDeletesSelectedRowAndAppends() {
    DebugPageWgt page;
    auto *table = page.findChild<QTableView *>("tableViewFormula");
    auto *add = page.findChild<QPushButton *>("btnAddFormula");
    auto *remove = page.findChild<QPushButton *>("btnRmvFormula");
    QVERIFY(table && add && remove);
    QCOMPARE(add->text(), QStringLiteral("新增"));
    QCOMPARE(remove->text(), QStringLiteral("删除选中行"));
    QCOMPARE(table->model()->rowCount(), 1);
    QVERIFY(!remove->isEnabled());
    add->click();
    add->click();
    QCOMPARE(table->model()->rowCount(), 3);
    table->model()->setData(table->model()->index(1, 0),
                            int(FormulaType::P1Only), Qt::EditRole);
    table->selectRow(0);
    add->click(); // append after row 2, rather than inserting after row 0
    QCOMPARE(table->model()->rowCount(), 4);
    QCOMPARE(table->model()->index(1, 0).data(Qt::EditRole).toInt(),
             int(FormulaType::P1Only));

    table->clearSelection();
    QVERIFY(!remove->isEnabled());
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnRmvFormula_clicked"));
    QCOMPARE(table->model()->rowCount(), 4);

    table->selectRow(1);
    remove->click();
    QCOMPARE(table->model()->rowCount(), 3);
    QCOMPARE(table->model()->index(1, 0).data(Qt::EditRole).toInt(),
             int(FormulaType::P1OverP2));
    while (table->model()->rowCount() > 1)
      remove->click();
    QCOMPARE(table->model()->rowCount(), 1);
    QVERIFY(!remove->isEnabled());
  }

  void debugDataTablesMirrorRowSelection() {
    DebugPageWgt page;
    auto *raw = page.findChild<QTableView *>("tableViewData");
    auto *result = page.findChild<QTableView *>("tableViewResult");
    QVERIFY(raw && result);
    auto *rawModel = qobject_cast<QStandardItemModel *>(raw->model());
    auto *resultModel = qobject_cast<QStandardItemModel *>(result->model());
    QVERIFY(rawModel && resultModel);
    rawModel->setRowCount(2);
    resultModel->setRowCount(2);
    raw->selectRow(1);
    QCOMPARE(result->selectionModel()->selectedRows().size(), 1);
    QCOMPARE(result->selectionModel()->selectedRows().first().row(), 1);
    result->clearSelection();
    QVERIFY(raw->selectionModel()->selectedRows().isEmpty());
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
  }
  void concentrationVisibilityPersistsAndReloads() {
    auto item = fixture(2); QVERIFY(item);
    auto sub = item->m_subItemPtrVect.first();
    SubItemWgt widget;
    QSignalSpy changes(&widget, &SubItemWgt::valueChange);
    widget.setSubItemPtr(sub);
    auto *visibility = widget.findChild<QComboBox *>("cbbConcentrationVisibility");
    QVERIFY(visibility);
    QCOMPARE(visibility->itemText(0), QStringLiteral("显示"));
    QCOMPARE(visibility->itemText(1), QStringLiteral("隐藏"));
    QCOMPARE(visibility->currentIndex(), 0);
    QCOMPARE(changes.count(), 0);

    for (int index : {1, 0}) {
      changes.clear();
      visibility->setCurrentIndex(index);
      QCOMPARE(changes.count(), 1);
      QVERIFY(!qx::dao::update(sub).isValid());
      QSqlQuery query(qx::QxSqlDatabase::getSingleton()->getDatabase());
      query.prepare("SELECT hide_concentration, name FROM t_sub_item WHERE id = ?");
      query.addBindValue(static_cast<qlonglong>(sub->m_id));
      QVERIFY(query.exec()); QVERIFY(query.next());
      QCOMPARE(query.value(0).toInt(), index);
      QCOMPARE(query.value(1).toString(), sub->m_name);

      auto saved = QSharedPointer<SubItemPo>::create();
      saved->m_id = sub->m_id;
      QVERIFY(!qx::dao::fetch_by_id(saved).isValid());
      SubItemWgt reloaded;
      QSignalSpy loadedChanges(&reloaded, &SubItemWgt::valueChange);
      reloaded.setSubItemPtr(saved);
      auto *savedVisibility = reloaded.findChild<QComboBox *>("cbbConcentrationVisibility");
      QVERIFY(savedVisibility);
      QCOMPARE(savedVisibility->currentIndex(), index);
      QCOMPARE(loadedChanges.count(), 0);
    }
  }
  void detailsDescribeConcentrationVisibility() {
    auto item = fixture(2); QVERIFY(item);
    SubItemWgt widget;
    widget.setSubItemPtr(item->m_subItemPtrVect.first());
    auto *visibility = widget.findChild<QComboBox *>("cbbConcentrationVisibility");
    QVERIFY(visibility);
    for (int index : {0, 1}) {
      visibility->setCurrentIndex(index);
      const auto html = ItemInfoHtmlRenderer::buildHtml(item);
      QVERIFY(html.contains(QStringLiteral("溶度数值")));
      QVERIFY(html.contains(index == 0 ? QStringLiteral("显示") : QStringLiteral("隐藏")));
      QVERIFY(!html.contains(QStringLiteral("检测类型")));
      QVERIFY(!html.contains(QStringLiteral("定性")));
      QVERIFY(!html.contains(QStringLiteral("定量")));
    }
  }
  void concentrationVisibilityProtocolMapping_data() {
    QTest::addColumn<bool>("hidden");
    QTest::newRow("shows") << false;
    QTest::newRow("hides") << true;
  }
  void concentrationVisibilityProtocolMapping() {
    QFETCH(bool, hidden);
    fluor::ItemPackage source;
    auto *sub = source.mutable_item()->add_subitems();
    sub->set_hideconcentration(hidden);
    sub->set_name("Target"); sub->set_unit("ng/mL"); sub->set_decimal(3);
    source.mutable_item()->add_samptypes(0);
    auto *fit = source.add_fittings();
    fit->set_method(static_cast<int>(calibfit::FittingAlgo::Linear));
    fit->set_linemax(100);
    fit->mutable_coefficients()->add_scalars(1);
    fit->mutable_coefficients()->add_scalars(0);
    auto *range = source.add_rangeprofiles()->add_ranges();
    range->set_minvalue(0); range->set_maxvalue(100); range->set_isnormal(true);
    source.add_bindings(); // All four indices refer to the first entry.

    item_io::QtPackage codec;
    ItemPtr item;
    QVector<FittingPtr> curves;
    QVERIFY(codec.fromProto(source, item, curves));
    QCOMPARE(item->m_subItemPtrVect.first()->m_hideConcentration, hidden);
    fluor::ItemPackage normalized;
    QVERIFY(codec.toProto(item, curves, normalized));
    QCOMPARE(normalized.item().subitems(0).hideconcentration(), hidden);
    QCOMPARE(normalized.item().subitems(0).name(), std::string("Target"));
    QCOMPARE(normalized.item().subitems(0).decimal(), 3u);

    QByteArray qr, card;
    QVERIFY(codec.toQrBytes(item, curves, qr));
    QVERIFY(codec.toCardBytes(item, curves, card));
    ItemPtr fromQr, fromCard;
    QVector<FittingPtr> qrCurves, cardCurves;
    QVERIFY(codec.fromQrBytes(qr, fromQr, qrCurves));
    QVERIFY(codec.fromCardBytes(card, fromCard, cardCurves));
    QCOMPARE(fromQr->m_subItemPtrVect.first()->m_hideConcentration, hidden);
    QCOMPARE(fromCard->m_subItemPtrVect.first()->m_hideConcentration, hidden);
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
    QCOMPARE(editor->count(), 6);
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
  void debugCreatesReagentWithCurrentParameters() {
    auto previous = fixture(2); QVERIFY(previous);
    prepareDebug();
    auto config = cfg::App::instance().read<DbgCfg>();
    config.m_pointCount = 650;
    config.m_pos1Vect.push_back(510); config.m_pos2Vect.push_back(590);
    config.m_numberVect.push_back(21);
    config.m_formulaTypeVect = {0, 1, 4, 8};
    config.m_formulaP1Vect = {4, 1, 1, 4};
    config.m_formulaP2Vect = {0, 0, 2, 1};
    config.m_formulaP3Vect = {3, 4, 0, 2};
    config.m_isRemoveBase = false;
    config.m_peakAlgor = PeakAlgor::PCM_HalfArea;
    cfg::App::instance().write(config);
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    auto *peaks = page.findChild<QTableView *>("tableViewPeak")->model();
    QVERIFY(peaks->setData(peaks->index(4, 0), 520));
    QVERIFY(peaks->setData(peaks->index(4, 1), 640));
    QVERIFY(peaks->setData(peaks->index(4, 2), 23));
    QByteArray frame(650 * 2, '\0');
    for (int i = 0; i < 650; ++i)
      qToBigEndian<uint16_t>(i == 450 ? 900 : 200,
          reinterpret_cast<uchar *>(frame.data()) + i * 2);
    QVERIFY(QMetaObject::invokeMethod(&page, "onSignalAcqReceivedFromDevice", Qt::DirectConnection,
        Q_ARG(QByteArray, frame), Q_ARG(uint32_t, 650u), Q_ARG(bool, false),
        Q_ARG(QString, QStringLiteral("new-reagent-source"))));
    const auto before = qx::dao::count<ItemPo>();
    const auto rawBefore = qx::dao::count<RawDataPo>();
    bool opened = false, inheritedPointCount = false;
    QTimer::singleShot(0, &page, [&] {
      auto *dialog = qobject_cast<NewItemDlg *>(QApplication::activeModalWidget());
      if (!dialog) return;
      opened = true;
      auto *points = dialog->findChild<QSpinBox *>("sbxColle");
      inheritedPointCount = points->value() == 650 && points->isReadOnly();
      dialog->findChild<QLineEdit *>("letName")->setText("FromDebug");
      dialog->findChild<QLineEdit *>("letCode")->setText("FromDebug");
      dialog->findChild<QLineEdit *>("letBatch")->setText("DebugBatch");
      dialog->findChild<QComboBox *>("cbbDevType")->setCurrentIndex(1);
      dialog->findChild<QPushButton *>("btnOk")->click();
    });
    page.findChild<QPushButton *>("btnAsNewReagent")->click();
    QCoreApplication::processEvents();
    QVERIFY2(opened, "As new reagent must open the existing new-item dialog");
    QVERIFY(inheritedPointCount);
    QCOMPARE(qx::dao::count<ItemPo>(), before + 1);
    auto item = DataSrv::instance().itemPtr(); QVERIFY(item);
    QVERIFY(item->m_id != previous->m_id);
    QCOMPARE(item->m_name, QString("FromDebug"));
    QCOMPARE(item->m_deviceType, DeviceType::DT_Animal);
    QCOMPARE(item->m_collectingPoints, 650u);
    QCOMPARE(item->m_serialNumber, 1u);
    QCOMPARE(item->m_peakAlgor, PeakAlgor::PCM_HalfArea);
    QVERIFY(!item->m_isRemoveBase);
    QCOMPARE(item->m_peakPtrVect.size(), 5);
    QCOMPARE(item->m_peakPtrVect[4]->m_startPos, 520u);
    QCOMPARE(item->m_peakPtrVect[4]->m_endPos, 640u);
    QCOMPARE(item->m_peakPtrVect[4]->m_number, 23u);
    QVERIFY(item->m_peakPtrVect[4] != page.peakRanges()[4]);
    QCOMPARE(item->m_subItemPtrVect.size(), 4);
    for (int i = 0; i < 4; ++i) {
      const auto &sub = item->m_subItemPtrVect[i];
      QCOMPARE(int(sub->m_formulaType), config.m_formulaTypeVect[i]);
      QCOMPARE(int(sub->m_p1), config.m_formulaP1Vect[i]);
      QCOMPARE(int(sub->m_p2), config.m_formulaP2Vect[i]);
      QCOMPARE(int(sub->m_p3), config.m_formulaP3Vect[i]);
      QCOMPARE(sub->m_name, QString("Item%1").arg(i + 1));
      QVERIFY(sub->m_id > 0);
      QCOMPARE(sub->m_itemPtr->m_id, item->m_id);
    }
    QCOMPARE(item->m_sampTypePtrVect.size(), 1);
    auto *raw = page.findChild<QTableView *>("tableViewData");
    QCOMPARE(raw->model()->rowCount(), 1);
    QCOMPARE(raw->model()->index(0, 450).data().toInt(), 900);
    QCOMPARE(qx::dao::count<RawDataPo>(), rawBefore);
    QVERIFY(DataSrv::instance().rawDataMap().isEmpty());
    item->m_peakPtrVect[4]->m_startPos = 530;
    QCOMPARE(page.peakRanges()[4]->m_startPos, 520u);
    page.onLeave(EItem);
  }
  void debugCancellingNewReagentKeepsCurrentItem() {
    auto previous = fixture(2); QVERIFY(previous);
    prepareDebug();
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    const auto before = qx::dao::count<ItemPo>();
    bool opened = false;
    QTimer::singleShot(0, &page, [&] {
      auto *dialog = qobject_cast<NewItemDlg *>(QApplication::activeModalWidget());
      if (!dialog) return;
      opened = true;
      dialog->reject();
    });
    page.findChild<QPushButton *>("btnAsNewReagent")->click();
    QCoreApplication::processEvents();
    QVERIFY(opened);
    QCOMPARE(qx::dao::count<ItemPo>(), before);
    QCOMPARE(DataSrv::instance().itemPtr()->m_id, previous->m_id);
    QCOMPARE(page.peakRanges()[0]->m_startPos, 400u);
    page.onLeave(EDebug);
  }
  void debugRejectsInvalidReagentParameters_data() {
    QTest::addColumn<int>("issue");
    QTest::newRow("too-many-formulas") << 0;
    QTest::newRow("reversed-peak-range") << 1;
    QTest::newRow("range-outside-sampling-points") << 2;
    QTest::newRow("formula-references-missing-peak") << 3;
  }
  void debugRejectsInvalidReagentParameters() {
    QFETCH(int, issue);
    prepareDebug();
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    if (issue == 0) {
      for (int i = 0; i < 4; ++i)
        QVERIFY(QMetaObject::invokeMethod(&page, "on_btnAddFormula_clicked", Qt::DirectConnection));
    } else if (issue == 3) {
      auto *model = page.findChild<QTableView *>("tableViewFormula")->model();
      model->setData(model->index(0, 1), 4);
    } else {
      auto *model = page.findChild<QTableView *>("tableViewPeak")->model();
      model->setData(model->index(0, 1), issue == 1 ? 390 : 601);
    }
    const auto before = qx::dao::count<ItemPo>();
    bool warned = false;
    QTimer::singleShot(0, &page, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      warned = qobject_cast<QMessageBox *>(dialog);
      if (dialog) dialog->reject();
    });
    page.findChild<QPushButton *>("btnAsNewReagent")->click();
    QCoreApplication::processEvents();
    QVERIFY(warned);
    QCOMPARE(qx::dao::count<ItemPo>(), before);
    page.onLeave(EDebug);
  }
  void debugFailedReagentSaveKeepsCurrentItem() {
    auto previous = fixture(2); QVERIFY(previous);
    prepareDebug();
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    QSqlQuery query(qx::QxSqlDatabase::getSingleton()->getDatabase());
    QVERIFY(query.exec("CREATE TRIGGER reject_debug_reagent BEFORE INSERT ON t_item "
                       "BEGIN SELECT RAISE(ABORT, 'debug-save-failure'); END"));
    const auto before = qx::dao::count<ItemPo>();
    const auto subBefore = qx::dao::count<SubItemPo>();
    const auto peakBefore = qx::dao::count<PeakPo>();
    const auto rangeBefore = qx::dao::count<RangePo>();
    const auto sampleBefore = qx::dao::count<SampTypePo>();
    bool opened = false, warned = false;
    QTimer responder;
    connect(&responder, &QTimer::timeout, &page, [&] {
      if (auto *dialog = qobject_cast<NewItemDlg *>(QApplication::activeModalWidget())) {
        opened = true;
        dialog->findChild<QLineEdit *>("letName")->setText("FailedDebug");
        dialog->findChild<QLineEdit *>("letCode")->setText("FailedDebug");
        dialog->findChild<QPushButton *>("btnOk")->click();
      } else if (auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
        warned = true;
        message->accept();
      }
    });
    responder.start(10);
    page.findChild<QPushButton *>("btnAsNewReagent")->click();
    responder.stop();
    QVERIFY(query.exec("DROP TRIGGER reject_debug_reagent"));
    QVERIFY(opened);
    QVERIFY(warned);
    QCOMPARE(qx::dao::count<ItemPo>(), before);
    QCOMPARE(qx::dao::count<SubItemPo>(), subBefore);
    QCOMPARE(qx::dao::count<PeakPo>(), peakBefore);
    QCOMPARE(qx::dao::count<RangePo>(), rangeBefore);
    QCOMPARE(qx::dao::count<SampTypePo>(), sampleBefore);
    QCOMPARE(DataSrv::instance().itemPtr()->m_id, previous->m_id);
    page.onLeave(EDebug);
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
  void chartAreaFollowsOriginalCalculation_data() {
    QTest::addColumn<int>("algorithm");
    QTest::addColumn<bool>("removeBaseline");
    for (int algorithm = 0; algorithm < 3; ++algorithm)
      for (bool remove : {false, true})
        QTest::newRow(qPrintable(QString("%1-%2").arg(algorithm).arg(remove)))
            << algorithm << remove;
  }
  void chartAreaFollowsOriginalCalculation() {
    QFETCH(int, algorithm);
    QFETCH(bool, removeBaseline);
    const PeakInfo config[] = {{PeakType::PT_C, 10, 80, 21},
                               {PeakType::PT_T3, 460, 599, 21}};
    PeakPtrVect peaks;
    for (const auto &p : config) {
      auto peak = QSharedPointer<PeakPo>::create();
      peak->m_peakType = p.type;
      peak->m_startPos = p.startPos;
      peak->m_endPos = p.endPos;
      peak->m_number = p.number;
      peaks.append(peak);
    }
    std::vector<uint16_t> samples(600, 100);
    for (int i = 70; i <= 80; ++i) samples[i] = 800;
    samples[80] = 1000;
    for (int i = 460; i <= 470; ++i) samples[i] = 1600;
    samples[460] = 2000;
    samples[81] = 50000;
    samples[459] = 55000;
    SignalAnalyzer analyzer;
    analyzer.setPeakInfo(config, 2);
    QVERIFY(analyzer.findPeaksPos(samples.data(), samples.size()));
    QVERIFY(analyzer.calcPeaksResult(static_cast<PeakAlgor>(algorithm), removeBaseline));
    RawDataChartView chart;
    chart.resize(1000, 500);
    chart.applyTheme(ThemeMode::VsLight);
    chart.setPointCount(600);
    chart.setPeakVect(peaks);
    chart.setPeakAlgor(algorithm);
    chart.appendRawData(analyzer.analysis());
    chart.setCurrentRow(0);
    chart.show();
    QCoreApplication::processEvents();
    const bool half = algorithm == int(PeakAlgor::PCM_HalfArea);
    const int pointCount = half ? (removeBaseline ? 11 : 1) : 21;
    QVector<QPair<qreal, qreal>> bounds;
    for (auto *series : chart.findChild<QChartView *>()->chart()->series()) {
      auto *area = qobject_cast<QAreaSeries *>(series);
      if (!area) continue;
      QVERIFY(area->isVisible());
      const auto upper = area->upperSeries()->pointsVector();
      const auto lower = area->lowerSeries()->pointsVector();
      QCOMPARE(upper.size(), pointCount);
      QCOMPARE(lower.size(), pointCount);
      bounds.append(qMakePair(upper.first().x(), upper.last().x()));
      for (int i = 0; i < upper.size(); ++i) QCOMPARE(upper[i].x(), lower[i].x());
    }
    std::sort(bounds.begin(), bounds.end());
    const QVector<QPair<qreal, qreal>> expected = half
        ? (removeBaseline ? QVector<QPair<qreal, qreal>>{{70, 80}, {460, 470}}
                          : QVector<QPair<qreal, qreal>>{{81, 81}, {459, 459}})
        : QVector<QPair<qreal, qreal>>{{70, 90}, {450, 470}};
    QCOMPARE(bounds, expected);
    QVERIFY(chart.grab().save(QDir::temp().filePath(
        QString("peak-original-window-%1-%2.png").arg(algorithm).arg(removeBaseline))));
  }
  void chartUsesProcessedSignalWhenBaselineRemovalEnabled_data() {
    QTest::addColumn<int>("algorithm");
    QTest::addColumn<bool>("removeBaseline");
    QTest::addColumn<int>("correctedState");
    for (int algorithm = 0; algorithm < 3; ++algorithm) {
      QTest::newRow(qPrintable(QString("%1-raw").arg(algorithm)))
          << algorithm << false << 0;
      for (int state = 0; state < 3; ++state)
        QTest::newRow(qPrintable(QString("%1-corrected-%2").arg(algorithm).arg(state)))
            << algorithm << true << state;
    }
  }
  void chartUsesProcessedSignalWhenBaselineRemovalEnabled() {
    QFETCH(int, algorithm);
    QFETCH(bool, removeBaseline);
    QFETCH(int, correctedState);
    const PeakInfo config{PeakType::PT_C, 2, 6, 3};
    const std::vector<uint16_t> samples{3000, 3000, 200, 200, 900,
                                       200, 200, 3000, 3000};
    SignalAnalyzer analyzer;
    analyzer.setPeakInfo(&config, 1);
    QVERIFY(analyzer.findPeaksPos(samples.data(), samples.size()));
    QVERIFY(analyzer.calcPeaksResult(static_cast<PeakAlgor>(algorithm), removeBaseline));
    auto analysis = analyzer.analysis();
    if (correctedState == 1) analysis.correctedSignal.clear();
    if (correctedState == 2) analysis.correctedSignal.pop_back();
    const bool displayedCorrected = removeBaseline && correctedState == 0;
    auto peak = QSharedPointer<PeakPo>::create();
    peak->m_peakType = config.type;
    peak->m_startPos = config.startPos;
    peak->m_endPos = config.endPos;
    peak->m_number = config.number;
    RawDataChartView chart;
    chart.resize(1000, 500);
    chart.applyTheme(ThemeMode::VsLight);
    chart.setPointCount(samples.size());
    chart.setPeakVect({peak});
    chart.setPeakAlgor(algorithm);
    chart.appendRawData(analysis);
    chart.setCurrentRow(0);
    chart.show();
    QCoreApplication::processEvents();
    const QVector<qreal> expected = displayedCorrected
        ? QVector<qreal>{0, 0, 0, 0, 700, 0, 0, 0, 0}
        : QVector<qreal>{3000, 3000, 200, 200, 900, 200, 200, 3000, 3000};
    auto *plot = chart.findChild<QChartView *>()->chart();
    int waves = 0, areas = 0;
    for (auto *series : plot->series()) {
      if (auto *wave = qobject_cast<QLineSeries *>(series)) {
        if (wave->property("ignoreForMax").toBool()) continue;
        ++waves;
        QCOMPARE(wave->count(), expected.size());
        for (int i = 0; i < expected.size(); ++i)
          QCOMPARE(wave->at(i), QPointF(i, expected[i]));
      }
      if (auto *area = qobject_cast<QAreaSeries *>(series)) {
        ++areas;
        const auto upper = area->upperSeries()->pointsVector();
        const auto lower = area->lowerSeries()->pointsVector();
        const qreal threshold = algorithm == int(PeakAlgor::PCM_HalfArea)
            ? (displayedCorrected ? 350 : (removeBaseline ? 550 : 450)) : 0;
        const QPointF peakPoint(4, displayedCorrected ? 700 : 900);
        QVERIFY(upper.contains(peakPoint));
        QVERIFY(lower.contains(QPointF(4, threshold)));
      }
    }
    QCOMPARE(waves, 1);
    QCOMPARE(areas, 1);
    const auto *axis = qobject_cast<QtCharts::QValueAxis *>(plot->axes(Qt::Vertical).first());
    QVERIFY(axis);
    if (displayedCorrected) {
      QVERIFY(axis->max() >= 700);
      QVERIFY(axis->max() < 3000);
    } else {
      QVERIFY(axis->max() >= 3000);
    }
    QCOMPARE(analyzer.analysis().raw, samples);
    QVERIFY(chart.grab().save(QDir::temp().filePath(
        QString("peak-baseline-chart-%1-%2-%3.png")
            .arg(algorithm).arg(removeBaseline).arg(correctedState))));
  }
  void debugBaselineCheckboxRebuildsCurveFromCachedSignal() {
    prepareDebug();
    DebugPageWgt page;
    bindPage(page);
    page.onEnter(EDebug);
    auto *remove = page.findChild<QCheckBox *>("cbxIsRemove");
    auto *algorithm = page.findChild<QComboBox *>("cbbCalcType");
    auto *raw = page.findChild<QTableView *>("tableViewData");
    auto *chart = page.findChild<RawDataChartView *>("chartWgt");
    QVERIFY(remove && algorithm && raw && chart);
    QCOMPARE(page.pointCount(), 600);
    algorithm->setCurrentIndex(int(PeakAlgor::PCM_Area));
    remove->setChecked(false);
    QByteArray frame(600 * 2, '\0');
    for (int i = 0; i < 600; ++i)
      qToBigEndian<uint16_t>(i == 450 ? 900 : 200,
          reinterpret_cast<uchar *>(frame.data()) + i * 2);
    QVERIFY(QMetaObject::invokeMethod(&page, "onSignalAcqReceivedFromDevice", Qt::DirectConnection,
        Q_ARG(QByteArray, frame), Q_ARG(uint32_t, 600u), Q_ARG(bool, false),
        Q_ARG(QString, QStringLiteral("baseline-regression"))));
    QCOMPARE(raw->model()->rowCount(), 1);
    auto pointValue = [&](int x) {
      for (auto *series : chart->findChild<QChartView *>()->chart()->series())
        if (auto *wave = qobject_cast<QLineSeries *>(series))
          if (!wave->property("ignoreForMax").toBool()) return wave->at(x).y();
      return qreal(kInvalidSignalResult);
    };
    QCOMPARE(pointValue(450), qreal(900));
    QCOMPARE(pointValue(200), qreal(200));
    remove->setChecked(true);
    QCOMPARE(pointValue(450), qreal(700));
    QCOMPARE(pointValue(200), qreal(0));
    QCOMPARE(raw->model()->rowCount(), 1);
    QCOMPARE(raw->model()->index(0, 450).data().toInt(), 900);
    remove->setChecked(false);
    QCOMPARE(pointValue(450), qreal(900));
    QCOMPARE(pointValue(200), qreal(200));
  }
  void measurementShowsConfiguredLinesOnly() {
    auto item = fixture(2); QVERIFY(item);
    MeasPageWgt page; bindPage(page); page.onEnter(ETest);
    auto *results = page.findChild<QTableView *>("tableViewResult");
    auto *stats = page.findChild<QTableView *>("tableViewStatis");
    QVERIFY(results && stats);
    for (int i = 0; i < results->model()->columnCount(); ++i) {
      const auto header = results->model()->headerData(i, Qt::Horizontal).toString();
      if (header.startsWith("C ") || header.startsWith("T1 "))
        QVERIFY(!results->isColumnHidden(i));
      if (header.startsWith("T2 ") || header.startsWith("T3 ") || header.startsWith("T4 ")) {
        QVERIFY(results->isColumnHidden(i));
        QVERIFY(stats->isRowHidden(i));
      }
    }
    QVERIFY(results->model()->headerData(0, Qt::Horizontal).toString().contains("C/T1"));
  }
  void fifthTargetProjectEditingAndPackaging() {
    auto item = fixture(6); QVERIFY(item);
    item->m_topPeakType = item->m_bottomPeakType = PeakType::PT_T5;
    ItemPageWgt page; bindPage(page); page.onEnter(EItem);
    auto *cardCount = page.findChild<QComboBox *>("cbbPeakSize"); QVERIFY(cardCount);
    QCOMPARE(cardCount->count(), 5);
    QCOMPARE(cardCount->currentText(), QString("五联卡"));
    auto *table = page.findChild<QTableView *>("tableView"); QVERIFY(table);
    QCOMPARE(table->model()->rowCount(), 6);
    QCOMPARE(table->model()->headerData(5, Qt::Vertical).toString(), QString("T5"));
    QCOMPARE(page.findChild<QComboBox *>("cbbTopType")->currentText(), QString("T5"));
    QCOMPARE(page.findChild<QComboBox *>("cbbBottomType")->currentText(), QString("T5"));
    QVERIFY(page.setPeakRange(5, 335, 385));
    auto *subCount = page.findChild<QComboBox *>("cbbSubItemSize"); QVERIFY(subCount);
    QCOMPARE(subCount->count(), 5);
    subCount->setCurrentIndex(4);
    auto *tabs = page.findChild<QTabWidget *>("tabWidget"); QVERIFY(tabs);
    QCOMPARE(tabs->count(), 5);
    auto *formula = tabs->widget(4)->findChild<FormulaCfgWgt *>(); QVERIFY(formula);
    formula->findChild<QComboBox *>("cbbP1")->setCurrentIndex(5);
    formula->findChild<QComboBox *>("cbbP2")->setCurrentIndex(0);
    QCOMPARE(int(item->m_subItemPtrVect[4]->m_p1), int(PeakType::PT_T5));
    item_io::QtPackage codec;
    QByteArray qr, card;
    const auto profiles = prepareCodecProfiles(item);
    QCOMPARE(profiles.size(), 1);
    QVERIFY(codec.toQrBytes(item, profiles, qr));
    QVERIFY(codec.toCardBytes(item, profiles, card));
    ItemPtr decoded; QVector<FittingPtr> fits;
    QVERIFY(codec.fromQrBytes(qr, decoded, fits));
    QCOMPARE(decoded->m_peakPtrVect.size(), 6);
    QCOMPARE(decoded->m_subItemPtrVect.size(), 5);
    QCOMPARE(int(decoded->m_peakPtrVect[5]->m_peakType), int(PeakType::PT_T5));
    QCOMPARE(decoded->m_peakPtrVect[5]->m_startPos, 335u);
    QCOMPARE(int(decoded->m_subItemPtrVect[4]->m_p1), int(PeakType::PT_T5));
    QVERIFY(codec.fromCardBytes(card, decoded, fits));
    QCOMPARE(decoded->m_subItemPtrVect.size(), 5);
    cardCount->setCurrentIndex(3);
    QCOMPARE(item->m_peakPtrVect.size(), 5);
    cardCount->setCurrentIndex(4);
    QCOMPARE(item->m_peakPtrVect.size(), 6);
    QCOMPARE(item->m_peakPtrVect[5]->m_startPos, 335u);
  }
  void fourthTargetProjectEditingAndPackaging() {
    auto item = fixture(5); QVERIFY(item);
    item->m_topPeakType = item->m_bottomPeakType = static_cast<PeakType>(4);
    ItemPageWgt page; bindPage(page); page.onEnter(EItem);
    QCOMPARE(page.findChild<QComboBox *>("cbbTopType")->currentText(), QString("T4"));
    QCOMPARE(page.findChild<QComboBox *>("cbbBottomType")->currentText(), QString("T4"));
    auto *table = page.findChild<QTableView *>("tableView"); QVERIFY(table);
    QCOMPARE(table->model()->rowCount(), 6);
    QCOMPARE(table->model()->headerData(4, Qt::Vertical).toString(), QString("T4"));
    QVERIFY(!table->isRowHidden(4));
    QVERIFY(page.setPeakRange(4, 520, 580));
    auto *subCount = page.findChild<QComboBox *>("cbbSubItemSize"); QVERIFY(subCount);
    QCOMPARE(subCount->count(), 5);
    subCount->setCurrentIndex(3);
    auto *tabs = page.findChild<QTabWidget *>("tabWidget"); QVERIFY(tabs);
    QCOMPARE(tabs->count(), 4);
    auto *formula = tabs->widget(3)->findChild<FormulaCfgWgt *>(); QVERIFY(formula);
    formula->findChild<QComboBox *>("cbbP1")->setCurrentIndex(4);
    formula->findChild<QComboBox *>("cbbP2")->setCurrentIndex(0);
    QCOMPARE(int(item->m_subItemPtrVect[3]->m_p1), 4);
    item_io::QtPackage codec;
    QByteArray qr;
    const auto profiles = prepareCodecProfiles(item);
    QCOMPARE(profiles.size(), 1);
    QVERIFY(codec.toQrBytes(item, profiles, qr));
    ItemPtr decoded; QVector<FittingPtr> fits;
    QVERIFY(codec.fromQrBytes(qr, decoded, fits));
    QCOMPARE(decoded->m_peakPtrVect.size(), 5);
    QCOMPARE(decoded->m_subItemPtrVect.size(), 4);
    QCOMPARE(int(decoded->m_topPeakType), 4);
    QCOMPARE(int(decoded->m_bottomPeakType), 4);
    QCOMPARE(decoded->m_peakPtrVect[4]->m_startPos, 520u);
    QCOMPARE(int(decoded->m_subItemPtrVect[3]->m_p1), 4);
    page.findChild<QComboBox *>("cbbPeakSize")->setCurrentIndex(0);
    QCOMPARE(item->m_peakPtrVect.size(), 2);
    page.findChild<QComboBox *>("cbbPeakSize")->setCurrentIndex(3);
    QCOMPARE(item->m_peakPtrVect.size(), 5);
    QCOMPARE(item->m_peakPtrVect[4]->m_startPos, 520u);
    page.resize(1250, 750); page.show(); QCoreApplication::processEvents();
    QVERIFY(page.grab().save(QDir::temp().filePath("four-target-project.png")));
  }
  void legacyQrHasOnlyConfiguredPeaks() {
    for (int count = 2; count <= 4; ++count) {
      auto item = fixture(count); QVERIFY(item);
      item_io::QtPackage codec;
      QByteArray qr, card;
      const auto profiles = prepareCodecProfiles(item);
    QCOMPARE(profiles.size(), 1);
    QVERIFY(codec.toQrBytes(item, profiles, qr));
      QVERIFY(codec.toCardBytes(item, profiles, card));
      item_io::pkg::PkgCodec::Header header;
      QVERIFY(item_io::pkg::PkgCodec::peekHeader(
          {reinterpret_cast<const uint8_t *>(card.constData()), size_t(card.size())}, header));
      QCOMPARE(int(header.ver), 2);
      ItemPtr decoded; QVector<FittingPtr> fits;
      QVERIFY(codec.fromQrBytes(qr, decoded, fits));
      QCOMPARE(decoded->m_peakPtrVect.size(), count);
      QCOMPARE(decoded->m_subItemPtrVect.size(), 1);
      for (int i = 0; i < count; ++i) {
        QCOMPARE(int(decoded->m_peakPtrVect[i]->m_peakType), i);
        QCOMPARE(decoded->m_peakPtrVect[i]->m_startPos, item->m_peakPtrVect[i]->m_startPos);
      }
    }
  }
  void fifthTargetDebugConfigRoundTrip() {
    prepareDebug();
    auto config = cfg::App::instance().read<DbgCfg>();
    config.m_pos1Vect.push_back(510);
    config.m_pos2Vect.push_back(590);
    config.m_numberVect.push_back(21);
    config.m_pos1Vect.push_back(330);
    config.m_pos2Vect.push_back(390);
    config.m_numberVect.push_back(21);
    config.m_formulaP1Vect = {5};
    config.m_formulaP2Vect = {0};
    cfg::App::instance().write(config);
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    QCOMPARE(page.peakRanges().size(), 6);
    auto *cardCount = page.findChild<QComboBox *>("cbbPeak"); QVERIFY(cardCount);
    QCOMPARE(cardCount->count(), 5);
    QCOMPARE(cardCount->currentText(), QString("五联卡"));
    auto *table = page.findChild<QTableView *>("tableViewPeak"); QVERIFY(table);
    QCOMPARE(table->model()->headerData(5, Qt::Vertical).toString(), QString("T5"));
    QVERIFY(page.setPeakRange(5, 335, 385));
    cardCount->setCurrentIndex(3);
    QCOMPARE(page.peakRanges().size(), 5);
    cardCount->setCurrentIndex(4);
    QCOMPARE(page.peakRanges().size(), 6);
    QCOMPARE(page.peakRanges()[5]->m_startPos, 335u);
    page.save(); page.onEnter(EDebug);
    QCOMPARE(page.peakRanges().size(), 6);
    QCOMPARE(page.peakRanges()[5]->m_endPos, 385u);
    QCOMPARE(cfg::App::instance().read<DbgCfg>().m_formulaP1Vect, std::vector<int>({5}));
    auto *results = page.findChild<QTableView *>("tableViewResult"); QVERIFY(results);
    QCOMPARE(results->model()->headerData(6, Qt::Horizontal).toString(), QString("T5/C"));
    QVERIFY(!results->isColumnHidden(5));
    cardCount->setCurrentIndex(3);
    QVERIFY(!results->isColumnHidden(4));
    QVERIFY(results->isColumnHidden(5));
  }
  void fourthTargetDebugConfigRoundTrip() {
    prepareDebug();
    auto config = cfg::App::instance().read<DbgCfg>();
    config.m_pos1Vect.push_back(510); config.m_pos2Vect.push_back(590);
    config.m_numberVect.push_back(21); config.m_formulaP1Vect = {4};
    config.m_formulaP2Vect = {0};
    cfg::App::instance().write(config);
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    QCOMPARE(page.peakRanges().size(), 5);
    auto *table = page.findChild<QTableView *>("tableViewPeak"); QVERIFY(table);
    QCOMPARE(table->model()->headerData(4, Qt::Vertical).toString(), QString("T4"));
    QVERIFY(page.setPeakRange(4, 520, 580));
    page.findChild<QComboBox *>("cbbPeak")->setCurrentIndex(0);
    QCOMPARE(page.peakRanges().size(), 2);
    page.findChild<QComboBox *>("cbbPeak")->setCurrentIndex(3);
    QCOMPARE(page.peakRanges().size(), 5);
    QCOMPARE(page.peakRanges()[4]->m_startPos, 520u);
    page.save(); page.onEnter(EDebug);
    QCOMPARE(page.peakRanges().size(), 5);
    QCOMPARE(page.peakRanges()[4]->m_endPos, 580u);
    QCOMPARE(cfg::App::instance().read<DbgCfg>().m_formulaP1Vect, std::vector<int>({4}));
    auto *results = page.findChild<QTableView *>("tableViewResult"); QVERIFY(results);
    QCOMPARE(results->model()->headerData(6, Qt::Horizontal).toString(), QString("T4/C"));
    page.resize(1250, 750); page.show(); QCoreApplication::processEvents();
    QVERIFY(page.grab().save(QDir::temp().filePath("four-target-debug.png")));
  }
  void fifthTargetMeasurementAndExport() {
    auto item = fixture(6); QVERIFY(item);
    for (int i = 1; i < 5; ++i) {
      auto sub = QSharedPointer<SubItemPo>::create();
      sub->m_id = -1;
      sub->m_name = QString("Target%1").arg(i + 1);
      sub->m_itemPtr = item;
      item->m_subItemPtrVect.append(sub);
    }
    for (int i = 0; i < 5; ++i) {
      item->m_subItemPtrVect[i]->m_p1 = static_cast<PeakType>(i + 1);
      item->m_subItemPtrVect[i]->m_p2 = PeakType::PT_C;
      item->m_subItemPtrVect[i]->m_formulaType = FormulaType::P1OverP2;
    }
    item->m_peakAlgor = PeakAlgor::PCM_Peak;
    item->m_isRemoveBase = false;
    for (const auto &peak : item->m_peakPtrVect)
      peak->m_number = 1;
    MeasPageWgt page; bindPage(page); page.onEnter(ETest);
    auto *results = page.findChild<QTableView *>("tableViewResult"); QVERIFY(results);
    QCOMPARE(results->model()->columnCount(), 11);
    QCOMPARE(results->model()->headerData(4, Qt::Horizontal).toString(), QString("T5/C"));
    QVERIFY(!results->isColumnHidden(4));
    QVERIFY(!results->isColumnHidden(10));
    auto raw = QSharedPointer<RawDataPo>::create();
    raw->m_id = -1;
    raw->m_solubIdx = 0;
    raw->m_rawData = QByteArray(4 + 600 * 2, '\0');
    const int positions[] = {450, 140, 280, 40, 550, 350};
    for (int i = 0; i < 6; ++i)
      qToBigEndian<uint16_t>(uint16_t((i + 1) * 10),
          reinterpret_cast<uchar *>(raw->m_rawData.data()) + 4 + positions[i] * 2);
    DataSrv::instance().rawDataMap()["0"].append(raw);
    QVERIFY(QMetaObject::invokeMethod(&page, "onSwitchRawData", Qt::DirectConnection));
    QCOMPARE(results->model()->index(0, 4).data().toDouble(), 6.0);
    QCOMPARE(results->model()->index(0, 10).data().toDouble(), 60.0);
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnCalcResult_clicked", Qt::DirectConnection));
    auto *stats = page.findChild<QTableView *>("tableViewStatis"); QVERIFY(stats);
    QCOMPARE(stats->model()->index(4, 0).data().toDouble(), 6.0);
    const QString path = m_directory->filePath("fifth-target.csv");
    QString error; QVERIFY2(page.exportData(path, &error), qPrintable(error));
    QFile summary(path); QVERIFY(summary.open(QIODevice::ReadOnly));
    const auto csv = summary.readAll();
    QVERIFY(csv.contains(QStringLiteral("T5 信号值").toUtf8()));
    QVERIFY(csv.contains(QStringLiteral("T5 原始峰高").toUtf8()));
    const auto rows = parseCsv(csv);
    const int resultSection = csvSection(rows, QStringLiteral("计算结果"));
    QVERIFY(resultSection >= 0 && resultSection + 2 < rows.size());
    const auto &header = rows[resultSection + 1];
    QCOMPARE(header.size(), 18); // 测次、五公式、六信号值、六原始峰高。
    QCOMPARE(rows[resultSection + 2].value(header.indexOf(QStringLiteral("T5 信号值"))),
             QStringLiteral("60.00000"));
  }
  void fourthTargetMeasurementAndExport() {
    auto item = fixture(5); QVERIFY(item);
    for (int i = 1; i < 4; ++i) {
      auto sub = QSharedPointer<SubItemPo>::create();
      sub->m_id = -1; sub->m_name = QString("Target%1").arg(i + 1);
      sub->m_itemPtr = item; item->m_subItemPtrVect.append(sub);
    }
    for (int i = 0; i < 4; ++i) {
      item->m_subItemPtrVect[i]->m_p1 = static_cast<PeakType>(i + 1);
      item->m_subItemPtrVect[i]->m_p2 = PeakType::PT_C;
      item->m_subItemPtrVect[i]->m_formulaType = FormulaType::P1OverP2;
    }
    item->m_peakAlgor = PeakAlgor::PCM_Peak; item->m_isRemoveBase = false;
    for (const auto &peak : item->m_peakPtrVect) peak->m_number = 1;
    MeasPageWgt page; bindPage(page); page.onEnter(ETest);
    auto *results = page.findChild<QTableView *>("tableViewResult"); QVERIFY(results);
    QCOMPARE(results->model()->columnCount(), 11);
    QCOMPARE(results->model()->headerData(3, Qt::Horizontal).toString(), QString("T4/C"));
    QVERIFY(!results->isColumnHidden(3)); QVERIFY(!results->isColumnHidden(9));
    auto raw = QSharedPointer<RawDataPo>::create();
    raw->m_id = -1; raw->m_solubIdx = 0;
    raw->m_rawData = QByteArray(4 + 600 * 2, '\0');
    const int positions[] = {450, 140, 280, 40, 550};
    for (int i = 0; i < 5; ++i)
      qToBigEndian<uint16_t>(uint16_t((i + 1) * 10),
          reinterpret_cast<uchar *>(raw->m_rawData.data()) + 4 + positions[i] * 2);
    DataSrv::instance().rawDataMap()["0"].append(raw);
    QVERIFY(QMetaObject::invokeMethod(&page, "onSwitchRawData", Qt::DirectConnection));
    QCOMPARE(results->model()->index(0, 3).data().toDouble(), 5.0);
    QCOMPARE(results->model()->index(0, 9).data().toDouble(), 50.0);
    QVERIFY(QMetaObject::invokeMethod(&page, "on_btnCalcResult_clicked", Qt::DirectConnection));
    auto *stats = page.findChild<QTableView *>("tableViewStatis"); QVERIFY(stats);
    QCOMPARE(stats->model()->index(3, 0).data().toDouble(), 5.0);
    const QString path = m_directory->filePath("four-target.csv");
    QString error; QVERIFY2(page.exportData(path, &error), qPrintable(error));
    QFile summary(path); QVERIFY(summary.open(QIODevice::ReadOnly));
    const auto csv = summary.readAll();
    QVERIFY(csv.contains(QStringLiteral("原始数据").toUtf8()));
    QVERIFY(csv.contains(QStringLiteral("T4 信号值").toUtf8()));
    QVERIFY(csv.contains(QStringLiteral("T4 原始峰高").toUtf8()));
    QVERIFY(!QFile::exists(m_directory->filePath("four-target_process.csv")));
    const auto rows = parseCsv(csv);
    const int resultSection = csvSection(rows, QStringLiteral("计算结果"));
    QVERIFY(resultSection >= 0 && resultSection + 2 < rows.size());
    const auto &header = rows[resultSection + 1];
    QCOMPARE(header.size(), 15); // 测次、四公式、五信号值、五原始峰高。
    QCOMPARE(rows[resultSection + 2].value(header.indexOf(QStringLiteral("T4 信号值"))),
             QStringLiteral("50.00000"));
    QCOMPARE(rows[resultSection + 2].value(header.indexOf(QStringLiteral("T4 原始峰高"))),
             QStringLiteral("50.00000"));
    page.resize(1250, 750); page.show(); QCoreApplication::processEvents();
    QVERIFY(page.grab().save(QDir::temp().filePath("four-target-measurement.png")));
  }
  void measurementExportIncludesAllGroupsAndEscapesNames() {
    auto item = fixture(2); QVERIFY(item);
    item->m_peakAlgor = PeakAlgor::PCM_Peak; item->m_isRemoveBase = true;
    for (const auto &peak : item->m_peakPtrVect) peak->m_number = 1;
    auto sub = item->m_subItemPtrVect[0];
    const QString name = QStringLiteral("Target, \"A\"");
    sub->m_name = name; sub->m_formulaType = FormulaType::P1OverP2;
    sub->m_p1 = PeakType::PT_C; sub->m_p2 = PeakType::PT_T1;
    auto serum = QSharedPointer<SampTypePo>::create();
    serum->m_id = -1; serum->m_itemPtr = item; serum->m_sampType = SampType::Serum;
    item->m_sampTypePtrVect.append(serum);
    MeasPageWgt page; bindPage(page); page.onEnter(ETest);
    auto &cache = DataSrv::instance().rawDataMap();
    cache["0"] = {measurementRaw(item, 0, 0, signalFrame(100, 60)),
                  measurementRaw(item, 0, 1, signalFrame(160, 90)),
                  measurementRaw(item, 0, 0, signalFrame(120, 70))};
    cache["1"] = {measurementRaw(item, 1, 0, signalFrame(200, 80)),
                  measurementRaw(item, 1, 0, {})};
    auto *samples = page.findChild<QListWidget *>("listSampType");
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    auto *data = page.findChild<QTableView *>("tableViewData");
    QVERIFY(samples && solutions && data);
    samples->setCurrentRow(1); solutions->setCurrentRow(1);
    QCOMPARE(data->model()->rowCount(), 2);
    QTemporaryDir output; QVERIFY(output.isValid());
    const QString path = output.filePath("all-groups.csv");
    QString error; QVERIFY2(page.exportData(path, &error), qPrintable(error));
    QCOMPARE(QDir(output.path()).entryList({"*.csv"}, QDir::Files),
             QStringList{"all-groups.csv"});
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
    const auto bytes = file.readAll();
    QVERIFY(bytes.contains("\"Target, \"\"A\"\""));
    const auto rows = parseCsv(bytes);
    const QString formula = name + QStringLiteral(":C/T1");
    struct ExpectedGroup { QString sample, solution; int count, raw, corrected; };
    const ExpectedGroup expected[] = {
        {QStringLiteral("全血"), QStringLiteral("溶液1"), 2, 100, 80},
        {QStringLiteral("全血"), QStringLiteral("溶液2"), 1, 160, 140},
        {QStringLiteral("血清"), QStringLiteral("溶液1"), 2, 200, 180}};
    QVector<int> groupStarts;
    for (const auto &group : expected) {
      int start = -1;
      for (int i = 0; i < rows.size(); ++i)
        if (rows[i].size() == 1 && rows[i][0].contains(group.sample) &&
            rows[i][0].contains(group.solution)) { start = i; break; }
      QVERIFY2(start >= 0, qPrintable(group.sample + "/" + group.solution));
      groupStarts << start;
    }
    QVERIFY(groupStarts[0] < groupStarts[1] && groupStarts[1] < groupStarts[2]);
    for (int g = 0; g < 3; ++g) {
      const auto &group = expected[g];
      const int end = g + 1 < groupStarts.size() ? groupStarts[g + 1] : rows.size();
      const int corrected = csvSection(rows, QStringLiteral("原始数据（去本底）"), groupStarts[g], end);
      const int raw = csvSection(rows, QStringLiteral("原始数据（未去本底）"), groupStarts[g], end);
      const int result = csvSection(rows, QStringLiteral("计算结果"), groupStarts[g], end);
      const int stats = csvSection(rows, QStringLiteral("统计结果"), groupStarts[g], end);
      QVERIFY(raw >= 0 && corrected > raw && result > corrected && stats > result);
      for (int section : {corrected, raw}) {
        QCOMPARE(rows[section + 1].size(), 601);
        QVERIFY(rows[section + 1][0].contains(QStringLiteral("测次")));
        QCOMPARE(rows[section + 1][1], QStringLiteral("0"));
        QCOMPARE(rows[section + 1][600], QStringLiteral("599"));
        QCOMPARE(rows[section + 2].size(), 601);
      }
      QCOMPARE(rows[corrected + 2][451].toInt(), group.corrected);
      QCOMPARE(rows[raw + 2][451].toInt(), group.raw);
      QCOMPARE(rows[corrected + 2][1], QStringLiteral("0"));
      QCOMPARE(rows[raw + 2][1], QStringLiteral("20"));
      QCOMPARE(rows[result + 1], (QStringList{QStringLiteral("测次"), formula,
          QStringLiteral("C 信号值"), QStringLiteral("T1 信号值"),
          QStringLiteral("C 原始峰高"), QStringLiteral("T1 原始峰高")}));
      for (int r = 0; r < group.count; ++r)
        QCOMPARE(rows[result + 2 + r].value(0), QString::number(r + 1));
      const auto nextRow = rows[result + 2 + group.count].value(0);
      QVERIFY(nextRow.isEmpty() || nextRow == QStringLiteral("统计结果"));
      QCOMPARE(rows[result + 2][1], g == 2 ? QStringLiteral("3.00000") : QStringLiteral("2.00000"));
      QCOMPARE(rows[result + 2][2], QString::number(group.corrected, 'f', 5));
      QCOMPARE(rows[result + 2][4], QString::number(group.raw, 'f', 5));
      QCOMPARE(rows[stats + 1], (QStringList{QStringLiteral("项目"), QStringLiteral("平均值"),
          QStringLiteral("标准差"), QStringLiteral("变异系数")}));
      if (g == 0) {
        bool checkedDeviation = false;
        for (int i = stats + 2; i < end; ++i)
          if (rows[i].value(0) == QStringLiteral("C 信号值")) {
            QCOMPARE(rows[i], (QStringList{QStringLiteral("C 信号值"), "90.00000", "14.14214", "0.15713"}));
            checkedDeviation = true;
          }
        QVERIFY(checkedDeviation);
      }
      if (g == 2)
        QCOMPARE(rows[result + 3], (QStringList{"2", "N/A", "N/A", "N/A", "N/A", "N/A"}));
    }
    QCOMPARE(samples->currentRow(), 1); QCOMPARE(solutions->currentRow(), 1);
    QCOMPARE(data->model()->rowCount(), 2);
  }
  void debugExportWritesOneCsvPerDeviceWithCurrentResults() {
    prepareDebug();
    auto config = cfg::App::instance().read<DbgCfg>();
    config.m_pos1Vect.resize(2); config.m_pos2Vect.resize(2);
    config.m_numberVect = {1, 1};
    cfg::App::instance().write(config);
    DebugPageWgt page; bindPage(page); page.onEnter(EDebug);
    page.findChild<QComboBox *>("cbbCalcType")->setCurrentIndex(int(PeakAlgor::PCM_Peak));
    page.findChild<QCheckBox *>("cbxIsRemove")->setChecked(true);
    const QStringList serials{"csv-device-A", "csv-device-B"};
    for (int i = 0; i < serials.size(); ++i)
      QVERIFY(QMetaObject::invokeMethod(&page, "onSignalAcqReceivedFromDevice", Qt::DirectConnection,
          Q_ARG(QByteArray, signalFrame(i == 0 ? 100 : 200, i == 0 ? 60 : 80)),
          Q_ARG(uint32_t, 600u), Q_ARG(bool, false), Q_ARG(QString, serials[i])));
    auto *devices = page.findChild<QComboBox *>("cbbDevice");
    auto *results = page.findChild<QTableView *>("tableViewResult");
    QVERIFY(devices && results);
    devices->setCurrentIndex(devices->findData(serials[0]));
    QCOMPARE(results->model()->index(0, 0).data().toDouble(), 20.0);
    QCOMPARE(results->model()->index(0, 5).data().toDouble(), 2.0);
    QTemporaryDir output; QVERIFY(output.isValid());
    QString error; QVERIFY2(page.exportData(output.path(), &error), qPrintable(error));
    const auto files = QDir(output.path()).entryList({"*.csv"}, QDir::Files);
    QCOMPARE(files.size(), 2);
    for (int i = 0; i < serials.size(); ++i) {
      QString exported;
      for (const auto &name : files) if (name.contains(serials[i])) exported = name;
      QVERIFY(!exported.isEmpty()); QVERIFY(!exported.contains("_process"));
      QFile file(output.filePath(exported)); QVERIFY(file.open(QIODevice::ReadOnly));
      const auto rows = parseCsv(file.readAll());
      const int raw = csvSection(rows, QStringLiteral("原始数据"));
      const int result = csvSection(rows, QStringLiteral("结果"));
      const int stats = csvSection(rows, QStringLiteral("统计结果"));
      QVERIFY(raw >= 0 && result > raw && stats > result);
      QCOMPARE(rows[raw + 1].size(), 601);
      QCOMPARE(rows[raw + 2].size(), 601);
      QCOMPARE(rows[raw + 2][451].toInt(), i == 0 ? 100 : 200);
      QCOMPARE(rows[result + 1], (QStringList{QStringLiteral("测次"), "B_C", "B_T1", "C/T1"}));
      QCOMPARE(rows[result + 2], (QStringList{"1", "20.00000", "20.00000",
          i == 0 ? "2.00000" : "3.00000"}));
      QCOMPARE(rows[stats + 2].value(0), QStringLiteral("C/T1"));
      QCOMPARE(rows[stats + 2].value(1), i == 0 ? QStringLiteral("2.00000") : QStringLiteral("3.00000"));
      QCOMPARE(rows[stats + 2].value(2), QStringLiteral("N/A"));
      QCOMPARE(rows[stats + 2].value(3), QStringLiteral("N/A"));
    }
    QCOMPARE(devices->currentData().toString(), serials[0]);
    QCOMPARE(results->model()->index(0, 5).data().toDouble(), 2.0);
  }
  void emptyAndUnwritableExportsReportErrors() {
    auto item = fixture(2); QVERIFY(item);
    MeasPageWgt measurement; bindPage(measurement); measurement.onEnter(ETest);
    QTemporaryDir output; QVERIFY(output.isValid());
    QString error;
    QVERIFY(!measurement.exportData(output.filePath("empty.csv"), &error));
    QVERIFY(!error.isEmpty()); QVERIFY(!QFile::exists(output.filePath("empty.csv")));
    DataSrv::instance().rawDataMap()["0"].append(measurementRaw(item, 0, 0, signalFrame(100, 60)));
    error.clear();
    QVERIFY(!measurement.exportData(output.path(), &error));
    QVERIFY(!error.isEmpty());
    prepareDebug();
    DebugPageWgt debug; bindPage(debug); debug.onEnter(EDebug);
    error.clear(); QVERIFY(!debug.exportData(output.path(), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(QMetaObject::invokeMethod(&debug, "onSignalAcqReceivedFromDevice", Qt::DirectConnection,
        Q_ARG(QByteArray, signalFrame(100, 60)), Q_ARG(uint32_t, 600u), Q_ARG(bool, false),
        Q_ARG(QString, QStringLiteral("csv-errors"))));
    const QString blockedPath = output.filePath("file-is-not-a-directory");
    QFile blocked(blockedPath); QVERIFY(blocked.open(QIODevice::WriteOnly)); blocked.close();
    error.clear(); QVERIFY(!debug.exportData(blockedPath, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(QDir(output.path()).entryList({"*.csv"}, QDir::Files).size(), 0);
  }
  void englishCsvExportHeaders() {
    auto item = fixture(2); QVERIFY(item);
    item->m_peakAlgor = PeakAlgor::PCM_Peak; item->m_isRemoveBase = true;
    for (const auto &peak : item->m_peakPtrVect) peak->m_number = 1;
    QTranslator translator;
    QVERIFY(translator.load(":/Res/lan/en_US.qm"));
    QVERIFY(qApp->installTranslator(&translator));
    MeasPageWgt page; bindPage(page); page.onEnter(ETest);
    DataSrv::instance().rawDataMap()["0"].append(measurementRaw(item, 0, 0, signalFrame(100, 60)));
    QTemporaryDir output; QVERIFY(output.isValid());
    const QString path = output.filePath("english.csv");
    QString error; QVERIFY2(page.exportData(path, &error), qPrintable(error));
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
    const auto rows = parseCsv(file.readAll());
    const int corrected = csvSection(rows, QStringLiteral("Raw data (baseline removed)"));
    const int raw = csvSection(rows, QStringLiteral("Raw data (baseline included)"));
    const int results = csvSection(rows, QStringLiteral("Calculation Results"));
    const int stats = csvSection(rows, QStringLiteral("Statistics"));
    QVERIFY(raw >= 0 && corrected > raw && results > corrected && stats > results);
    QCOMPARE(rows[corrected + 1].value(0), QStringLiteral("Run\\Point"));
    QCOMPARE(rows[raw + 1].value(0), QStringLiteral("Run\\Point"));
    QCOMPARE(rows[corrected + 2].value(451), QStringLiteral("80"));
    QCOMPARE(rows[raw + 2].value(451), QStringLiteral("100"));
    QCOMPARE(rows[results + 1].value(0), QStringLiteral("Run"));
    QCOMPARE(rows[results + 2].value(1), QStringLiteral("2.00000"));
    QCOMPARE(rows[stats + 1], (QStringList{"Item", "Mean", "Standard deviation", "CV"}));
    qApp->removeTranslator(&translator);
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
  void debugReagentCreationSelectsAndOpensProject_data() {
    QTest::addColumn<int>("homePageIndex");
    QTest::newRow("first-home-page") << 0;
    QTest::newRow("later-home-page") << 1;
  }
  void debugReagentCreationSelectsAndOpensProject() {
    QFETCH(int, homePageIndex);
    const QString name = QString("DebugNavigation%1").arg(homePageIndex);
    prepareDebug();
    MainWindow window;
    window.resize(1280, 840); window.show();
    auto first = fixture(2); QVERIFY(first);
    auto second = fixture(2); QVERIFY(second);
    auto *model = DataSrv::instance().model();
    model->setPageSize(1);
    model->fetchFirstPage(); model->goToPage(homePageIndex);
    QCoreApplication::processEvents();
    QCOMPARE(model->currentPage(), homePageIndex);
    window.findChild<QToolButton *>("tbtnDebug")->click();
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget"); QVERIFY(stack);
    QCOMPARE(stack->currentIndex(), int(EDebug));
    window.findChild<DebugPageWgt *>()->findChild<QComboBox *>("cbbPeak")->setCurrentIndex(0);
    const auto before = qx::dao::count<ItemPo>();
    bool opened = false;
    QTimer::singleShot(0, &window, [&] {
      auto *dialog = qobject_cast<NewItemDlg *>(QApplication::activeModalWidget());
      if (!dialog) return;
      opened = true;
      dialog->findChild<QLineEdit *>("letName")->setText(name);
      dialog->findChild<QLineEdit *>("letCode")->setText(QString("DbgNav%1").arg(homePageIndex));
      dialog->grab().save(QDir::temp().filePath("debug-new-reagent-dialog.png"));
      dialog->findChild<QPushButton *>("btnOk")->click();
    });
    window.findChild<DebugPageWgt *>()->findChild<QPushButton *>("btnAsNewReagent")->click();
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    QVERIFY(opened);
    QCOMPARE(qx::dao::count<ItemPo>(), before + 1);
    QCOMPARE(stack->currentIndex(), int(EItem));
    QCOMPARE(model->currentPage(), 0);
    auto item = DataSrv::instance().itemPtr(); QVERIFY(item);
    QCOMPARE(item->m_name, name);
    for (const auto *name : {"tbtnItem", "tbtnTest", "tbtnFitting", "tbtnGenerate"})
      QVERIFY(window.findChild<QToolButton *>(name)->isEnabled());
    auto *home = window.findChild<QWidget *>("HomePageWgt"); QVERIFY(home);
    const auto selected = home->findChild<QTableView *>("tableView")->selectionModel()->selectedRows();
    QCOMPARE(selected.size(), 1);
    QCOMPARE(model->atRow(selected.first().row())->m_id, item->m_id);
    QVERIFY(window.grab().save(QDir::temp().filePath("debug-new-reagent-project.png")));
    window.findChild<QToolButton *>("tbtnHome")->click();
    QCoreApplication::processEvents();
    QCOMPARE(stack->currentIndex(), int(EHome));
    QCOMPARE(DataSrv::instance().itemPtr()->m_id, item->m_id);
  }
  void cleanupTestCase() { qx::QxSqlDatabase::getSingleton()->getDatabase().close(); }
};
QTEST_MAIN(PeakPageTest)
#include "PeakPageTest.moc"
