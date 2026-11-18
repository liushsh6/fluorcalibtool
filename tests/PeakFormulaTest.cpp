#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "database/codec/PkgCodec.hpp"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/widget/FormulaCfgWgt.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QTableView>
#include <QtTest>
#include <cmath>
#include <cstdlib>
#include <vector>

class PeakFormulaTest : public QObject {
  Q_OBJECT
private slots:
  void debugResultColumnsAndDefaultFormula() {
    DebugPageWgt page;
    auto *peakCount = page.findChild<QComboBox *>("cbbPeak");
    auto *resultTable = page.findChild<QTableView *>("tableViewResult");
    auto *formulaTable = page.findChild<QTableView *>("tableViewFormula");
    QVERIFY(peakCount);
    QVERIFY(resultTable);
    QVERIFY(formulaTable);
    peakCount->setCurrentIndex(1); // C, T1, T2
    const QStringList threePeaks{
        "T1/C", "C信号", "T1信号", "T2信号",
        "C本底", "T1本底", "T2本底"};
    QCOMPARE(resultTable->model()->columnCount(), threePeaks.size());
    for (int i = 0; i < threePeaks.size(); ++i)
      QCOMPARE(resultTable->model()->headerData(i, Qt::Horizontal).toString(),
               threePeaks.at(i));

    // Changing the user formula updates the first column without shifting peaks.
    QVERIFY(formulaTable->model()->setData(formulaTable->model()->index(0, 1),
                                           int(PeakType::PT_T2), Qt::EditRole));
    QCOMPARE(resultTable->model()->headerData(0, Qt::Horizontal).toString(),
             QString("T2/C"));
    QCOMPARE(resultTable->model()->headerData(1, Qt::Horizontal).toString(),
             QString("C信号"));

    peakCount->setCurrentIndex(2); // Adds T3 signal and baseline.
    QCOMPARE(resultTable->model()->columnCount(), 9);
    QCOMPARE(resultTable->model()->headerData(4, Qt::Horizontal).toString(),
             QString("T3信号"));
    QCOMPARE(resultTable->model()->headerData(8, Qt::Horizontal).toString(),
             QString("T3本底"));
    peakCount->setCurrentIndex(0); // Remove unconfigured peak columns.
    QCOMPARE(resultTable->model()->columnCount(), 5);
  }

  void debugPeakSignalsAndBaselines() {
    const PeakInfo windows[] = {{PeakType::PT_C, 0, 2, 1},
                                {PeakType::PT_T1, 3, 5, 1},
                                {PeakType::PT_T2, 6, 8, 1}};
    const uint16_t samples[] = {10, 100, 10, 20, 220, 20, 30, 330, 30};
    SignalAnalyzer analyzer;
    analyzer.setPeakInfo(windows, 3);
    for (bool removeBaseline : {false, true}) {
      QVERIFY(analyzer.findPeaksPos(samples, 9));
      QVERIFY(analyzer.calcPeaksResult(PeakAlgor::PCM_Peak, removeBaseline));
      QCOMPARE(analyzer.peakResultBy(PeakType::PT_C),
               removeBaseline ? 90.0 : 100.0);
      QCOMPARE(analyzer.peakResultBy(PeakType::PT_T1),
               removeBaseline ? 200.0 : 220.0);
      QCOMPARE(analyzer.peakResultBy(PeakType::PT_T2),
               removeBaseline ? 300.0 : 330.0);
      const auto &peaks = analyzer.analysis().peaks;
      QCOMPARE(peaks.size(), size_t(3));
      QCOMPARE(peaks[0].baseline, uint16_t(removeBaseline ? 10 : 0));
      QCOMPARE(peaks[1].baseline, uint16_t(removeBaseline ? 20 : 0));
      QCOMPARE(peaks[2].baseline, uint16_t(removeBaseline ? 30 : 0));
      QCOMPARE(analyzer.calcFinalResult(PeakType::PT_T1, PeakType::PT_C,
                                        PeakType::PT_T2, FormulaType::P1OverP2),
               analyzer.peakResultBy(PeakType::PT_T1) /
                   analyzer.peakResultBy(PeakType::PT_C));
    }
  }

  void labexAlgorithmSelectorState() {
    DebugPageWgt page;
    auto *selection = page.findChild<QComboBox *>("cbbCalcType");
    auto *remove = page.findChild<QCheckBox *>("cbxIsRemove");
    QVERIFY(selection && remove);
    QCOMPARE(selection->count(), 5);
    QCOMPARE(selection->itemText(3), QStringLiteral("9: 荧光最高峰面积"));
    QCOMPARE(selection->itemText(4), QStringLiteral("13: 荧光最高值求和减本底"));
    QVERIFY(remove->isHidden());
    for (int method : {3, 4}) {
      selection->setCurrentIndex(method);
      QVERIFY(remove->isChecked());
      QVERIFY(!remove->isEnabled());
    }
    selection->setCurrentIndex(1);
    QVERIFY(remove->isEnabled());
  }

  void labexLocalBaselineIntegration() {
    std::vector<uint16_t> samples(600, 100);
    for (int d = -4; d <= 4; ++d)
      samples[100 + d] += uint16_t((5 - std::abs(d)) * 20);
    for (std::size_t i = 240; i <= 390; ++i)
      samples[i] = 1000;
    for (int d = -4; d <= 4; ++d)
      samples[310 + d] += uint16_t((5 - std::abs(d)) * 15);

    const PeakInfo peaks[] = {{PeakType::PT_C, 40, 160, 60},
                              {PeakType::PT_T1, 240, 390, 60}};
    SignalAnalyzer analyzer;
    analyzer.setPeakInfo(peaks, 2);
    for (const auto method : {PeakAlgor::PCM_LabexLinearArea,
                              PeakAlgor::PCM_LabexMeanArea}) {
      QVERIFY(analyzer.findPeaksPos(samples.data(), samples.size()));
      // The independent background mode ignores the legacy shared switch.
      QVERIFY(analyzer.calcPeaksResult(method, false));
      const auto &analysis = analyzer.analysis();
      QVERIFY(analysis.complete);
      QVERIFY(analysis.removeBaseline);
      QCOMPARE(analysis.raw.size(), size_t(600));
      QCOMPARE(analysis.correctedSignal.size(), size_t(600));
      QCOMPARE(analysis.peaks.size(), size_t(2));
      const bool nine = method == PeakAlgor::PCM_LabexLinearArea;
      const std::size_t actualWidth = nine ? 24 : 60;
      QCOMPARE(analysis.peaks[0].corrected.samples.size(), actualWidth);
      QCOMPARE(analysis.peaks[1].corrected.samples.size(), actualWidth);
      const double expectedC = nine ? 500.0 / 24.0 : 500.0;
      const double expectedT1 = nine ? 375.0 / 24.0 : 375.0;
      QVERIFY(std::abs(analyzer.peakResultBy(PeakType::PT_C) -
                       expectedC) < 1e-9);
      QVERIFY(std::abs(analyzer.peakResultBy(PeakType::PT_T1) -
                       expectedT1) < 1e-9);
      QCOMPARE(analysis.peaks[0].peakIndex, size_t(100));
      QCOMPARE(analysis.peaks[1].peakIndex, size_t(310));
      QCOMPARE(analysis.peaks[0].baseline, uint16_t(100));
      QCOMPARE(analysis.peaks[1].baseline, uint16_t(1000));
      QCOMPARE(analysis.peaks[0].baselineSlope, 0.0);
      QCOMPARE(analysis.peaks[1].baselineSlope, 0.0);
    }
  }

  void labexInsufficientAreaReportsFailure() {
    SignalAnalyzer analyzer;
    const PeakInfo peak{PeakType::PT_C, 45, 55, 30};
    std::vector<uint16_t> samples(600, 100);
    samples[50] = 500;
    analyzer.setPeakInfo(&peak, 1);
    QVERIFY(analyzer.findPeaksPos(samples.data(), samples.size()));
    QVERIFY(!analyzer.calcPeaksResult(PeakAlgor::PCM_LabexMeanArea, true));
    QVERIFY(!analyzer.analysis().complete);
    QCOMPARE(QString::fromStdString(analyzer.analysis().error),
             QString("labex_insufficient_points"));
  }

  void labexUnqualifiedPeakHasZeroResponse() {
    SignalAnalyzer analyzer;
    const PeakInfo peak{PeakType::PT_C, 20, 80, 30};
    std::vector<uint16_t> samples(600, 200);
    analyzer.setPeakInfo(&peak, 1);
    QVERIFY(analyzer.findPeaksPos(samples.data(), samples.size()));
    QVERIFY(analyzer.calcPeaksResult(PeakAlgor::PCM_LabexMeanArea, true));
    QCOMPARE(analyzer.peakResultBy(PeakType::PT_C), 0.0);
    QVERIFY(analyzer.analysis().complete);
    QVERIFY(analyzer.analysis().peaks.front().corrected.executed);
  }

  void originalPFormulaInteraction() {
    FormulaCfgWgt widget;
    auto *method = widget.findChild<QComboBox *>("cbbFormulaType");
    QVERIFY(method);
    const QStringList formulas{"P1 / P2",        "P1",
                               "P1 + P2",        "P1 + P2 + P3",
                               "(P1 + P2) / P3", "P1 / (P1 + P2 + P3)",
                               "P1 / (P1 + P2)", "P1 / (P2 + P3)",
                               "P1 / P2 / P3"};
    const QStringList previews{"T1 / T2",        "T1",
                               "T1 + T2",        "T1 + T2 + C",
                               "(T1 + T2) / C",  "T1 / (T1 + T2 + C)",
                               "T1 / (T1 + T2)", "T1 / (T2 + C)",
                               "T1 / T2 / C"};
    const QStringList names{"C", "T1", "T2", "T3", "T4", "T5"};
    QCOMPARE(method->count(), formulas.size());
    for (int i = 0; i < formulas.size(); ++i) {
      QCOMPARE(method->itemText(i), formulas[i]);
      QCOMPARE(method->itemData(i).toInt(), i);
      widget.setValue(PeakType::PT_T1, PeakType::PT_T2, PeakType::PT_C,
                      static_cast<FormulaType>(i));
      PeakType p1, p2, p3;
      FormulaType type;
      widget.getValue(p1, p2, p3, type);
      QCOMPARE(int(p1), 1);
      QCOMPARE(int(p2), 2);
      QCOMPARE(int(p3), 0);
      QCOMPARE(int(type), i);
      QCOMPARE(widget.findChild<QLineEdit *>("letPreview")->text(),
               previews[i]);
      for (int p = 1; p <= 3; ++p) {
        auto *combo = widget.findChild<QComboBox *>(QString("cbbP%1").arg(p));
        QVERIFY(combo);
        QVERIFY(!combo->isHidden());
        QCOMPARE(combo->count(), names.size());
        for (int n = 0; n < names.size(); ++n) {
          QCOMPARE(combo->itemText(n), names[n]);
          QCOMPARE(combo->itemData(n).toInt(), n);
        }
      }
    }
    QCOMPARE(widget.findChild<QLabel *>("label")->text(), QString("P1:"));
    QCOMPARE(widget.findChild<QLabel *>("label_2")->text(), QString("P2:"));
    QCOMPARE(widget.findChild<QLabel *>("label_3")->text(), QString("P3:"));
  }
  void loadingKeepsParametersAndEmitsNoChanges() {
    FormulaCfgWgt widget;
    int changes = 0;
    connect(&widget, &FormulaCfgWgt::valueChange, this, [&]() { ++changes; });
    widget.setValue(PeakType::PT_C, PeakType::PT_T1, PeakType::PT_T3,
                    FormulaType::P1OverP2);
    QCOMPARE(changes, 0);
    PeakType p1, p2, p3;
    FormulaType type;
    widget.getValue(p1, p2, p3, type);
    QCOMPARE(int(p1), 0);
    QCOMPARE(int(p2), 1);
    QCOMPARE(int(p3), 3);
    widget.findChild<QComboBox *>("cbbP1")->setCurrentIndex(2);
    QCOMPARE(changes, 1);
    QCOMPARE(widget.findChild<QLineEdit *>("letPreview")->text(),
             QString("T2 / T1"));
    widget.getValue(p1, p2, p3, type);
    QCOMPARE(int(p1), 2);
    QCOMPARE(int(p2), 1);
    QCOMPARE(int(p3), 3);
  }
  void numericProtocolRoundTrips() {
    QCOMPARE(int(PeakType::PT_C), 0);
    QCOMPARE(int(PeakType::PT_T1), 1);
    QCOMPARE(int(PeakType::PT_T2), 2);
    QCOMPARE(int(PeakType::PT_T3), 3);
    QCOMPARE(int(PeakType::PT_T4), 4);
    QCOMPARE(int(PeakType::PT_T5), 5);
    fluor::ItemPackage original;
    auto *item = original.mutable_item();
    for (int i = 0; i < 4; ++i) {
      auto *peak = item->add_peaks();
      peak->set_peaktype(i);
      peak->set_startpos((3 - i) * 100);
      peak->set_endpos((3 - i) * 100 + 80);
      peak->set_number(21);
    }
    auto *sub = item->add_subitems();
    sub->set_p1(0);
    sub->set_p2(1);
    sub->set_p3(3);
    sub->set_formulatype(0);
    item->set_toppeaktype(2);
    item->set_bottompeaktype(0);
    item_io::PcBackend backend;
    item_io::pkg::PkgCodec codec(backend);
    const auto card = codec.protoToCard(original);
    QVERIFY(!card.empty());
    fluor::ItemPackage fromCard;
    QVERIFY(codec.cardToProto(item_io::ConstBuffer{card.data(), card.size()},
                              fromCard));
    QCOMPARE(fromCard.SerializeAsString(), original.SerializeAsString());
    const auto qr = codec.protoToQr(original);
    QVERIFY(!qr.empty());
    fluor::ItemPackage fromQr;
    QVERIFY(codec.qrToProto(qr, fromQr));
    QCOMPARE(fromQr.SerializeAsString(), original.SerializeAsString());
    FormulaCfgWgt widget;
    const auto &saved = fromQr.item().subitems(0);
    widget.setValue(static_cast<PeakType>(saved.p1()),
                    static_cast<PeakType>(saved.p2()),
                    static_cast<PeakType>(saved.p3()),
                    static_cast<FormulaType>(saved.formulatype()));
    QCOMPARE(widget.findChild<QLineEdit *>("letPreview")->text(),
             QString("C / T1"));
  }
  void concentrationVisibilityUsesWireTag8() {
    const auto *field = fluor::SubItem::descriptor()->FindFieldByNumber(8);
    QVERIFY(field);
    QCOMPARE(QString::fromStdString(field->name()),
             QString("hideConcentration"));
    QCOMPARE(field->type(), google::protobuf::FieldDescriptor::TYPE_BOOL);
  }
  void concentrationVisibilitySurvivesQrAndCard_data() {
    QTest::addColumn<bool>("hideConcentration");
    QTest::addColumn<QByteArray>("wirePayload");
    // Proto3 omits false; true is encoded at field 8 (wire key 0x40).
    QTest::newRow("show") << false << QByteArray();
    QTest::newRow("hide") << true << QByteArray::fromHex("4001");
  }
  void concentrationVisibilitySurvivesQrAndCard() {
    QFETCH(bool, hideConcentration);
    QFETCH(QByteArray, wirePayload);
    fluor::SubItem subItem;
    subItem.set_hideconcentration(hideConcentration);
    QCOMPARE(QByteArray::fromStdString(subItem.SerializeAsString()),
             wirePayload);
    fluor::SubItem fromProto;
    QVERIFY(
        fromProto.ParseFromArray(wirePayload.constData(), wirePayload.size()));
    QCOMPARE(fromProto.hideconcentration(), hideConcentration);

    fluor::ItemPackage original;
    *original.mutable_item()->add_subitems() = fromProto;
    item_io::PcBackend backend;
    item_io::pkg::PkgCodec codec(backend);
    const auto card = codec.protoToCard(original);
    QVERIFY(!card.empty());
    fluor::ItemPackage fromCard;
    QVERIFY(codec.cardToProto({card.data(), card.size()}, fromCard));
    QCOMPARE(fromCard.item().subitems_size(), 1);
    QCOMPARE(fromCard.item().subitems(0).hideconcentration(),
             hideConcentration);
    QCOMPARE(fromCard.SerializeAsString(), original.SerializeAsString());
    const auto qr = codec.protoToQr(original);
    QVERIFY(!qr.empty());
    fluor::ItemPackage fromQr;
    QVERIFY(codec.qrToProto(qr, fromQr));
    QCOMPARE(fromQr.item().subitems_size(), 1);
    QCOMPARE(fromQr.item().subitems(0).hideconcentration(), hideConcentration);
    QCOMPARE(fromQr.SerializeAsString(), original.SerializeAsString());
  }
  void widgetRenderSmoke() {
    FormulaCfgWgt widget;
    widget.setValue(PeakType::PT_T1, PeakType::PT_T2, PeakType::PT_C,
                    FormulaType::P1PlusP2OverP3);
    widget.resize(945, 72);
    widget.show();
    QCoreApplication::processEvents();
    QVERIFY(widget.grab().save(QDir::temp().filePath("peak-ct-formula.png")));
  }
  void savedNumericReferencesRemainStable() {
    SignalAnalyzer analyzer;
    // Deliberately unordered windows: first numbered peak is on the right.
    PeakInfo peaks[] = {{static_cast<PeakType>(0), 6, 8, 1},
                        {static_cast<PeakType>(1), 0, 2, 1},
                        {static_cast<PeakType>(2), 3, 5, 1}};
    uint16_t samples[] = {0, 12, 0, 0, 18, 0, 0, 6, 0};
    analyzer.setPeakInfo(peaks, 3);
    QVERIFY(analyzer.findPeaksPos(samples, 9));
    QVERIFY(analyzer.calcPeaksResult(PeakAlgor::PCM_Peak, false));
    QCOMPARE(analyzer.calcFinalResult(
                 static_cast<PeakType>(0), static_cast<PeakType>(1),
                 static_cast<PeakType>(2), FormulaType::P1OverP2),
             0.5);
    QCOMPARE(analyzer.calcFinalResult(
                 static_cast<PeakType>(1), static_cast<PeakType>(2),
                 static_cast<PeakType>(0), FormulaType::P1PlusP2OverP3),
             5.0);
    const std::array<double, 9> expected{{12.0 / 18, 12, 30, 36, 5, 12.0 / 36,
                                          12.0 / 30, 12.0 / 24, 12.0 / 18 / 6}};
    for (int i = 0; i < 9; ++i)
      QCOMPARE(analyzer.calcFinalResult(PeakType::PT_T1, PeakType::PT_T2,
                                        PeakType::PT_C,
                                        static_cast<FormulaType>(i)),
               expected[i]);
  }
  void fourthTargetCalculation_data() {
    QTest::addColumn<int>("algorithm");
    QTest::addColumn<bool>("removeBaseline");
    QTest::addColumn<double>("cResult");
    QTest::addColumn<double>("t4Result");
    for (int algorithm = 0; algorithm < 3; ++algorithm)
      for (bool remove : {false, true})
        QTest::newRow(qPrintable(QString("%1-%2").arg(algorithm).arg(remove)))
            // Half-area keeps only the height above the half-height threshold.
            << algorithm << remove << (algorithm == 2 ? 5.0 : 10.0)
            << (algorithm == 2 ? 25.0 : 50.0);
  }
  void fourthTargetCalculation() {
    QFETCH(int, algorithm);
    QFETCH(bool, removeBaseline);
    QFETCH(double, cResult);
    QFETCH(double, t4Result);
    SignalAnalyzer analyzer;
    const auto t4 = static_cast<PeakType>(4);
    // Unordered peak IDs catch accidental indexing by vector position.
    PeakInfo peaks[] = {{PeakType::PT_T2, 6, 8, 1},
                        {PeakType::PT_C, 0, 2, 1},
                        {PeakType::PT_T3, 9, 11, 1},
                        {PeakType::PT_T1, 3, 5, 1},
                        {t4, 12, 14, 1}};
    uint16_t samples[] = {0, 10, 0, 0, 20, 0, 0, 30, 0, 0, 40, 0, 0, 50, 0};
    analyzer.setPeakInfo(peaks, 5);
    QVERIFY(analyzer.findPeaksPos(samples, 15));
    QVERIFY(analyzer.calcPeaksResult(static_cast<PeakAlgor>(algorithm),
                                     removeBaseline));
    QCOMPARE(analyzer.analysis().peaks.size(), size_t(5));
    QCOMPARE(analyzer.peakResultBy(PeakType::PT_C), cResult);
    QCOMPARE(analyzer.peakResultBy(t4), t4Result);
    QCOMPARE(analyzer.calcFinalResult(t4, PeakType::PT_C, PeakType::PT_T3,
                                      FormulaType::P1OverP2),
             5.0);
  }
  void fifthTargetCalculation() {
    SignalAnalyzer analyzer;
    // Peak windows are intentionally unordered: numeric identity must win.
    const PeakInfo peaks[] = {
        {PeakType::PT_T5, 15, 17, 1}, {PeakType::PT_T2, 6, 8, 1},
        {PeakType::PT_C, 0, 2, 1},    {PeakType::PT_T4, 12, 14, 1},
        {PeakType::PT_T1, 3, 5, 1},   {PeakType::PT_T3, 9, 11, 1}};
    const uint16_t samples[] = {0, 10, 0, 0, 20, 0, 0, 30, 0,
                                0, 40, 0, 0, 50, 0, 0, 60, 0};
    analyzer.setPeakInfo(peaks, 6);
    QVERIFY(analyzer.findPeaksPos(samples, 18));
    QVERIFY(analyzer.calcPeaksResult(PeakAlgor::PCM_Peak, false));
    QCOMPARE(analyzer.analysis().peaks.size(), size_t(6));
    QCOMPARE(analyzer.peakResultBy(PeakType::PT_T5), 60.0);
    QCOMPARE(analyzer.calcFinalResult(PeakType::PT_T5, PeakType::PT_C,
                                      PeakType::PT_T1, FormulaType::P1OverP2),
             6.0);
  }
  void originalWindowAndBaselineSemantics_data() {
    QTest::addColumn<int>("algorithm");
    QTest::addColumn<bool>("removeBaseline");
    QTest::addColumn<unsigned>("start");
    QTest::addColumn<unsigned>("end");
    QTest::addColumn<unsigned>("number");
    QTest::addColumn<unsigned>("peakIndex");
    QTest::addColumn<unsigned>("left");
    QTest::addColumn<unsigned>("right");
    QTest::addColumn<QVector<quint16>>("values");
    QTest::addColumn<unsigned>("baseline");
    QTest::addColumn<double>("expected");
    struct Case {
      const char *name;
      unsigned start, end, number, peakIndex, left, right;
      QVector<quint16> values;
      unsigned baseline;
      std::array<double, 3> raw, corrected;
    };
    // Baseline: 7572c5e, the parent of 7f2c224 (numeric peak IDs unchanged).
    // Historical semantics: the center window keeps its full point count;
    // baseline removal leaves unconfigured samples zero in that window.
    const Case cases[] = {{"right-edge",
                           5,
                           9,
                           5,
                           9,
                           7,
                           11,
                           {10, 10, 10, 50, 100},
                           10,
                           {20032, 100160, 50000},
                           {26, 130, 45}},
                          {"left-edge",
                           5,
                           9,
                           5,
                           5,
                           3,
                           7,
                           {100, 50, 10, 10, 10},
                           10,
                           {20032, 100160, 50000},
                           {26, 130, 45}},
                          {"oversized-even-width",
                           5,
                           9,
                           20,
                           9,
                           0,
                           19,
                           {10, 10, 10, 50, 100},
                           10,
                           {37509, 750180, 125000},
                           {6.5, 130, 45}},
                          {"reversed-range",
                           9,
                           5,
                           5,
                           9,
                           7,
                           11,
                           {10, 10, 10, 50, 100},
                           10,
                           {20032, 100160, 50000},
                           {26, 130, 45}},
                          {"signal-start",
                           0,
                           3,
                           21,
                           0,
                           0,
                           10,
                           {100, 50, 10, 10},
                           30,
                           {350170.0 / 11, 350170, 175000},
                           {90.0 / 11, 90, 35}},
                          {"signal-end",
                           16,
                           25,
                           21,
                           19,
                           9,
                           19,
                           {10, 10, 50, 100},
                           30,
                           {350170.0 / 11, 350170, 175000},
                           {90.0 / 11, 90, 35}},
                          {"single-point",
                           8,
                           8,
                           21,
                           8,
                           0,
                           18,
                           {100},
                           100,
                           {900100.0 / 19, 900100, 200000},
                           {0, 0, 0}},
                          {"interior",
                           5,
                           9,
                           3,
                           7,
                           6,
                           8,
                           {10, 50, 100, 50, 10},
                           50,
                           {200.0 / 3, 200, 50},
                           {50.0 / 3, 50, 25}}};
    for (const auto &c : cases)
      for (int algorithm = 0; algorithm < 3; ++algorithm)
        for (bool remove : {false, true})
          QTest::newRow(qPrintable(
              QString("%1-%2-%3").arg(c.name).arg(algorithm).arg(remove)))
              << algorithm << remove << c.start << c.end << c.number
              << c.peakIndex << c.left << c.right << c.values
              << (remove ? c.baseline : 0u)
              << (remove ? c.corrected[algorithm] : c.raw[algorithm]);
  }
  void originalWindowAndBaselineSemantics() {
    QFETCH(int, algorithm);
    QFETCH(bool, removeBaseline);
    QFETCH(unsigned, start);
    QFETCH(unsigned, end);
    QFETCH(unsigned, number);
    QFETCH(unsigned, peakIndex);
    QFETCH(unsigned, left);
    QFETCH(unsigned, right);
    QFETCH(QVector<quint16>, values);
    QFETCH(unsigned, baseline);
    QFETCH(double, expected);
    std::vector<uint16_t> samples(20, 50000);
    const unsigned first = std::min(start, end);
    for (int i = 0; i < values.size(); ++i)
      samples[first + i] = values[i];
    SignalAnalyzer analyzer;
    const PeakInfo config{PeakType::PT_C, start, end, number};
    analyzer.setPeakInfo(&config, 1);
    QVERIFY(analyzer.findPeaksPos(samples.data(), samples.size()));
    QVERIFY(analyzer.calcPeaksResult(static_cast<PeakAlgor>(algorithm),
                                     removeBaseline));
    QCOMPARE(analyzer.peakResultBy(PeakType::PT_C), expected);
    const auto &peak = analyzer.analysis().peaks.front();
    QCOMPARE(peak.peakIndex, size_t(peakIndex));
    QCOMPARE(unsigned(peak.baseline), baseline);
    QCOMPARE(peak.raw.left, size_t(left));
    QCOMPARE(peak.raw.right, size_t(right));
    const auto &calculation = removeBaseline ? peak.corrected : peak.raw;
    QCOMPARE(calculation.left, size_t(left));
    QCOMPARE(calculation.right, size_t(right));
    QCOMPARE(calculation.samples.size(), size_t(right - left + 1));
    if (algorithm == int(PeakAlgor::PCM_Peak))
      QCOMPARE(calculation.divisor, double(right - left + 1));
    if (removeBaseline) {
      for (unsigned i = left; i <= right; ++i)
        if (i < peak.searchLeft || i > peak.searchRight)
          QCOMPARE(calculation.samples[i - left], 0.0);
    }
    if (algorithm == int(PeakAlgor::PCM_HalfArea) &&
        calculation.hasHalfSegment) {
      QVERIFY(calculation.segmentLeft >= left);
      QVERIFY(calculation.segmentRight <= right);
      QVERIFY(calculation.maximumIndex >= left &&
              calculation.maximumIndex <= right);
    }
  }
  void fifthTargetFormulaSurvivesQrAndCard() {
    fluor::ItemPackage original;
    auto *item = original.mutable_item();
    for (int i = 0; i < 6; ++i) {
      auto *peak = item->add_peaks();
      peak->set_peaktype(i);
      peak->set_startpos(i * 90);
      peak->set_endpos(i * 90 + 70);
      peak->set_number(1);
    }
    for (int i = 0; i < 5; ++i) {
      auto *sub = item->add_subitems();
      sub->set_name(QString("Target%1").arg(i + 1).toStdString());
      sub->set_p1(i + 1);
      sub->set_p2(0);
      sub->set_p3(2);
      sub->set_formulatype(0);
    }
    item_io::PcBackend backend;
    item_io::pkg::PkgCodec codec(backend);
    const auto card = codec.protoToCard(original);
    QVERIFY(!card.empty());
    fluor::ItemPackage decoded;
    QVERIFY(codec.cardToProto({card.data(), card.size()}, decoded));
    QCOMPARE(decoded.SerializeAsString(), original.SerializeAsString());
    const auto qr = codec.protoToQr(original);
    QVERIFY(!qr.empty());
    QVERIFY(codec.qrToProto(qr, decoded));
    QCOMPARE(decoded.SerializeAsString(), original.SerializeAsString());
    QCOMPARE(decoded.item().peaks_size(), 6);
    QCOMPARE(decoded.item().subitems_size(), 5);
    FormulaCfgWgt widget;
    const auto &saved = decoded.item().subitems(4);
    widget.setValue(static_cast<PeakType>(saved.p1()),
                    static_cast<PeakType>(saved.p2()),
                    static_cast<PeakType>(saved.p3()),
                    static_cast<FormulaType>(saved.formulatype()));
    QCOMPARE(widget.findChild<QLineEdit *>("letPreview")->text(),
             QString("T5 / C"));
  }
  void fourthTargetFormulaSurvivesQrAndCard() {
    fluor::ItemPackage original;
    auto *item = original.mutable_item();
    for (int i = 0; i < 5; ++i) {
      auto *peak = item->add_peaks();
      peak->set_peaktype(i);
      peak->set_startpos(i * 100);
      peak->set_endpos(i * 100 + 80);
    }
    for (int i = 0; i < 4; ++i) {
      auto *sub = item->add_subitems();
      sub->set_p1(i + 1);
      sub->set_p2(0);
      sub->set_p3(2);
      sub->set_formulatype(0);
    }
    item_io::PcBackend backend;
    item_io::pkg::PkgCodec codec(backend);
    const auto card = codec.protoToCard(original);
    QVERIFY(!card.empty());
    fluor::ItemPackage decoded;
    QVERIFY(codec.cardToProto({card.data(), card.size()}, decoded));
    QCOMPARE(decoded.SerializeAsString(), original.SerializeAsString());
    const auto qr = codec.protoToQr(original);
    QVERIFY(codec.qrToProto(qr, decoded));
    QCOMPARE(decoded.SerializeAsString(), original.SerializeAsString());
    const auto &saved = decoded.item().subitems(3);
    FormulaCfgWgt widget;
    widget.setValue(static_cast<PeakType>(saved.p1()),
                    static_cast<PeakType>(saved.p2()),
                    static_cast<PeakType>(saved.p3()),
                    static_cast<FormulaType>(saved.formulatype()));
    QCOMPARE(widget.findChild<QLineEdit *>("letPreview")->text(),
             QString("T4 / C"));
    PeakType p1, p2, p3;
    FormulaType type;
    widget.getValue(p1, p2, p3, type);
    QCOMPARE(int(p1), 4);
    QCOMPARE(int(p2), 0);
    QCOMPARE(int(p3), 2);
  }
};
QTEST_MAIN(PeakFormulaTest)
#include "PeakFormulaTest.moc"
