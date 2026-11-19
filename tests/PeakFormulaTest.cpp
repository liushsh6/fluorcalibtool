#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "database/calibfit/fluor/SignalSamples.hpp"
#include "database/codec/PkgCodec.hpp"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/widget/FormulaCfgWgt.h"
#include <QComboBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QTableView>
#include <QtTest>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "database/show/EnumMappings.h"
#include "middle/service/ItemEditSession.h"
#include "widgets/page/ItemPageWgt.h"
#include "database/store/DatabaseInitializer.hpp"
#include "middle/service/SignalExport.h"
#include "settings/DbgCfg.h"
#include <QTemporaryDir>

class PeakFormulaTest : public QObject {
  Q_OBJECT
  QTemporaryDir databaseDirectory;
  static QStringList visibleHeaders(QTableView *table) {
    QStringList labels;
    for (int column = 0; column < table->model()->columnCount(); ++column)
      if (!table->isColumnHidden(column))
        labels.append(table->model()->headerData(column, Qt::Horizontal).toString());
    return labels;
  }
private slots:
  void initTestCase() {
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(databaseDirectory.filePath("peaks.db"), &error),
             qPrintable(error));
    auto &app = cfg::App::instance();
    app.setFileName(databaseDirectory.filePath("settings.ini"));
    app.createSettings<DbgCfg>("Debug");
  }
  void cleanup() { ItemEditSession::instance().clear(); }
  void rawSamplesAreLittleEndianAndNeverTruncated() {
    const auto bytes=QByteArray::fromHex("3412cdab");
    std::vector<uint16_t> decoded;
    const auto *raw=reinterpret_cast<const uint8_t *>(bytes.constData());
    QVERIFY(fluor_signal::decodeLittleEndian(raw,bytes.size(),2,1280,decoded));
    QCOMPARE(decoded,std::vector<uint16_t>({0x1234,0xabcd}));
    QVERIFY(!fluor_signal::decodeLittleEndian(raw,3,2,1280,decoded));
    QVERIFY(decoded.empty());
    QVERIFY(!fluor_signal::decodeLittleEndian(raw,4,3,1280,decoded));
    QVERIFY(!fluor_signal::decodeLittleEndian(raw,4,0,1280,decoded));
    QVERIFY(!fluor_signal::decodeLittleEndian(raw,4,2,1,decoded));
  }
  void separatePeakTracesPreserveOverlapsAndRepeats() {
    SignalAnalysis analysis;
    analysis.raw = {100, 120, 140, 125};
    analysis.algorithm = PeakAlgor(9);
    analysis.complete = true;
    PeakAnalysis control, test;
    control.config.type = PeakType::PT_C;
    test.config.type = PeakType::PT_T1;
    control.calculated = test.calculated = true;
    control.trace.sampleIndices = {1, 2, 1};
    control.trace.samples = {-12.5, 2, -12.5};
    test.trace.sampleIndices = {1, 2};
    test.trace.samples = {7.25, 20};
    analysis.peaks = {control, test};

    QString csv;
    QTextStream stream(&csv);
    SignalExport::signalTable(stream, "raw", {analysis});
    SignalExport::peakTraceTable(stream, {analysis});
    QVERIFY(csv.contains("\"1\",\"100\",\"120\",\"140\",\"125\""));
    QVERIFY(csv.contains("\"1\",\"9\",\"C\",\"1\",\"1\",\"-12.5\""));
    QVERIFY(csv.contains("\"1\",\"9\",\"C\",\"3\",\"1\",\"-12.5\""));
    QVERIFY(csv.contains("\"1\",\"9\",\"T1\",\"1\",\"1\",\"7.25\""));

  }
  void completeCatalogUsesVendorIds() {
    DebugPageWgt page;
    auto *selection = page.findChild<QComboBox *>("cbbCalcType");
    QVERIFY(selection);
    QCOMPARE(selection->count(), 14);
    for (int id=0; id<14; ++id) {
      QCOMPARE(selection->itemData(id).toInt(), id);
      QCOMPARE(selection->itemText(id), EnumMappings::toText(PeakAlgor(id)));
      selection->setCurrentIndex(id);
    }
  }
  void hiddenBackgroundValueIsNotRewritten() {
    auto item=makeDefaultItemPo(); item.isRemoveBase=false;
    auto &session=ItemEditSession::instance();
    QVERIFY(session.create(item));
    ItemPageWgt page;
    auto *selection=page.findChild<QComboBox *>("cbbPeakType");
    QVERIFY(selection);
    QCOMPARE(selection->count(),14);
    QVERIFY(!session.current().isRemoveBase);
    for (int id=0;id<14;++id) {
      selection->setCurrentIndex(selection->findData(id));
      QCOMPARE(session.current().peakAlgor,qint64(id));
      QVERIFY(!session.current().isRemoveBase);
    }
  }
  void savingDebugSettingsPreservesHiddenBackground() {
    auto &app = cfg::App::instance();
    const DbgCfg original = app.read<DbgCfg>();
    for (const bool stored : {false, true}) {
      DbgCfg config = original;
      config.m_isRemoveBase = stored;
      config.m_peakAlgor = static_cast<PeakAlgor>(100);
      app.write(config);

      DebugPageWgt page;
      page.onEnter(EDebug);
      auto *selection = page.findChild<QComboBox *>("cbbCalcType");
      QVERIFY(selection);
      QCOMPARE(selection->currentData().toInt(),
               int(PeakAlgor::PCM_HighestPeakArea));
      selection->setCurrentIndex(selection->findData(13));
      page.save();

      QCOMPARE(app.read<DbgCfg>().m_peakAlgor, static_cast<PeakAlgor>(13));
      QCOMPARE(app.read<DbgCfg>().m_isRemoveBase, stored);
    }
    app.write(original);
  }
  void originalDllGaussianNine() {
    std::vector<uint16_t> raw(600);
    for (int i=0;i<600;++i) raw[i]=uint16_t(100+std::lround(1000*std::exp(-std::pow((i-100)/15.0,2))));
    SignalAnalyzer analyzer; const PeakInfo peak{PeakType::PT_C,40,145,60};
    analyzer.setPeakInfo(&peak,1);
    QVERIFY(analyzer.analyze(raw.data(),raw.size(),PeakAlgor(9)));
    QCOMPARE(analyzer.peakResultBy(PeakType::PT_C),634.375);
    const auto &p=analyzer.analysis().peaks.at(0);
    QCOMPARE(p.peakIndex,100);
    QCOMPARE(p.geometry.from,uint16_t(88));
    QCOMPARE(p.geometry.to,uint16_t(111));
    QCOMPARE(p.resultBits,uint32_t(0x441e9800));
  }
  void sixPeakIdentityAndFormulaErrors() {
    std::vector<uint16_t> raw(600,0); std::vector<PeakInfo> peaks;
    for (int i=0;i<6;++i) {
      const int position=50+i*80; raw[position]=uint16_t((i+1)*100);
      peaks.push_back({PeakType(i),uint32_t(position-5),uint32_t(position+5),1});
    }
    SignalAnalyzer analyzer; analyzer.setPeakInfo(peaks.data(),peaks.size());
    QVERIFY(analyzer.analyze(raw.data(),raw.size(),PeakAlgor(0)));
    for (int i=0;i<6;++i) QCOMPARE(analyzer.peakResultBy(PeakType(i)),double((i+1)*100));
    const auto ratio=analyzer.evaluateFormula(PeakType::PT_T5,PeakType::PT_C,PeakType::PT_T1,FormulaType::P1OverP2);
    QVERIFY(ratio.error.empty()); QCOMPARE(ratio.result,6.0);
    const auto invalid=analyzer.evaluateFormula(PeakType(99),PeakType::PT_C,PeakType::PT_T1,FormulaType::P1Only);
    QCOMPARE(QString::fromStdString(invalid.error),QString("missing_or_invalid_peak"));
    QVERIFY(std::isnan(invalid.result));
    raw[50]=0;
    QVERIFY(analyzer.analyze(raw.data(),raw.size(),PeakAlgor(0)));
    const auto zero=analyzer.evaluateFormula(PeakType::PT_T1,PeakType::PT_C,PeakType::PT_T2,FormulaType::P1OverP2);
    QCOMPARE(QString::fromStdString(zero.error),QString("zero_denominator"));
    QVERIFY(std::isnan(zero.result));
    QVERIFY(!analyzer.analyze(raw.data(),raw.size(),PeakAlgor(14)));
    QVERIFY(!analyzer.analysis().complete);
    QVERIFY(std::isnan(analyzer.peakResultBy(PeakType::PT_C)));
  }
  void validNoPeakKeepsOriginalSentinelAndZero() {
    std::vector<uint16_t> raw(600);
    for (int i=0;i<600;++i) raw[i]=uint16_t(100+i);
    SignalAnalyzer analyzer; const PeakInfo peak{PeakType::PT_C,40,145,60};
    analyzer.setPeakInfo(&peak,1);
    QVERIFY(analyzer.analyze(raw.data(),raw.size(),PeakAlgor(13)));
    QCOMPARE(analyzer.analysis().peaks.at(0).peakIndex,-1);
    QCOMPARE(analyzer.peakResultBy(PeakType::PT_C),0.0);
  }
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
    QCOMPARE(visibleHeaders(resultTable), threePeaks);

    // Changing the user formula updates the first column without shifting peaks.
    QVERIFY(formulaTable->model()->setData(formulaTable->model()->index(0, 1),
                                           int(PeakType::PT_T2), Qt::EditRole));
    QCOMPARE(visibleHeaders(resultTable).at(0), QString("T2/C"));
    QCOMPARE(visibleHeaders(resultTable).at(1), QString("C信号"));

    peakCount->setCurrentIndex(2); // Adds T3 signal and baseline.
    QCOMPARE(visibleHeaders(resultTable).size(), 9);
    QCOMPARE(visibleHeaders(resultTable).at(4), QString("T3信号"));
    QCOMPARE(visibleHeaders(resultTable).at(8), QString("T3本底"));
    peakCount->setCurrentIndex(0); // Remove unconfigured peak columns.
    QCOMPARE(visibleHeaders(resultTable).size(), 5);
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
