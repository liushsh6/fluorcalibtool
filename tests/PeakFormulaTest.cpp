#include <QtTest>
#include <QDir>
#include <QComboBox>
#include <QLabel>
#include "database/codec/PkgCodec.hpp"
#include "public/widgets/FormulaCfgWgt.h"
#include "database/calibfit/fluor/SignalAnalyzer.h"

class PeakFormulaTest : public QObject {
  Q_OBJECT
private slots:
  void originalPFormulaInteraction() {
    FormulaCfgWgt widget;
    auto *method = widget.findChild<QComboBox *>("cbbFormulaType");
    QVERIFY(method);
    const QStringList formulas{"P1 / P2", "P1", "P1 + P2", "P1 + P2 + P3",
      "(P1 + P2) / P3", "P1 / (P1 + P2 + P3)", "P1 / (P1 + P2)", "P1 / (P2 + P3)", "P1 / P2 / P3"};
    const QStringList previews{"T1 / T2", "T1", "T1 + T2", "T1 + T2 + C",
      "(T1 + T2) / C", "T1 / (T1 + T2 + C)", "T1 / (T1 + T2)", "T1 / (T2 + C)", "T1 / T2 / C"};
    const QStringList names{"C", "T1", "T2", "T3"};
    QCOMPARE(method->count(), formulas.size());
    for (int i = 0; i < formulas.size(); ++i) {
      QCOMPARE(method->itemText(i), formulas[i]);
      QCOMPARE(method->itemData(i).toInt(), i);
      widget.setValue(PeakType::PT_T1, PeakType::PT_T2, PeakType::PT_C, static_cast<FormulaType>(i));
      PeakType p1, p2, p3; FormulaType type;
      widget.getValue(p1, p2, p3, type);
      QCOMPARE(int(p1), 1); QCOMPARE(int(p2), 2); QCOMPARE(int(p3), 0); QCOMPARE(int(type), i);
      QCOMPARE(widget.findChild<QLabel *>("lblPreview")->text(), previews[i]);
      for (int p = 1; p <= 3; ++p) {
        auto *combo = widget.findChild<QComboBox *>(QString("cbbP%1").arg(p));
        QVERIFY(combo); QVERIFY(!combo->isHidden());
        QCOMPARE(combo->count(), 4);
        for (int n = 0; n < 4; ++n) {
          QCOMPARE(combo->itemText(n), names[n]); QCOMPARE(combo->itemData(n).toInt(), n);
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
    widget.setValue(PeakType::PT_C, PeakType::PT_T1, PeakType::PT_T3, FormulaType::P1OverP2);
    QCOMPARE(changes, 0);
    PeakType p1, p2, p3; FormulaType type;
    widget.getValue(p1, p2, p3, type);
    QCOMPARE(int(p1), 0); QCOMPARE(int(p2), 1); QCOMPARE(int(p3), 3);
    widget.findChild<QComboBox *>("cbbP1")->setCurrentIndex(2);
    QCOMPARE(changes, 1);
    QCOMPARE(widget.findChild<QLabel *>("lblPreview")->text(), QString("T2 / T1"));
    widget.getValue(p1, p2, p3, type);
    QCOMPARE(int(p1), 2); QCOMPARE(int(p2), 1); QCOMPARE(int(p3), 3);
  }
  void numericProtocolRoundTrips() {
    QCOMPARE(int(PeakType::PT_C), 0); QCOMPARE(int(PeakType::PT_T1), 1);
    QCOMPARE(int(PeakType::PT_T2), 2); QCOMPARE(int(PeakType::PT_T3), 3);
    fluor::ItemPackage original;
    auto *item = original.mutable_item();
    for (int i = 0; i < 4; ++i) {
      auto *peak = item->add_peaks();
      peak->set_peaktype(i); peak->set_startpos((3-i)*100);
      peak->set_endpos((3-i)*100+80); peak->set_number(21);
    }
    auto *sub = item->add_subitems();
    sub->set_p1(0); sub->set_p2(1); sub->set_p3(3); sub->set_formulatype(0);
    item->set_toppeaktype(2); item->set_bottompeaktype(0);
    item_io::PcBackend backend;
    item_io::pkg::PkgCodec codec(backend);
    const auto card = codec.protoToCard(original);
    QVERIFY(!card.empty());
    fluor::ItemPackage fromCard;
    QVERIFY(codec.cardToProto(item_io::ConstBuffer{card.data(), card.size()}, fromCard));
    QCOMPARE(fromCard.SerializeAsString(), original.SerializeAsString());
    const auto qr = codec.protoToQr(original);
    QVERIFY(!qr.empty());
    fluor::ItemPackage fromQr;
    QVERIFY(codec.qrToProto(qr, fromQr));
    QCOMPARE(fromQr.SerializeAsString(), original.SerializeAsString());
    FormulaCfgWgt widget;
    const auto &saved = fromQr.item().subitems(0);
    widget.setValue(static_cast<PeakType>(saved.p1()), static_cast<PeakType>(saved.p2()),
        static_cast<PeakType>(saved.p3()), static_cast<FormulaType>(saved.formulatype()));
    QCOMPARE(widget.findChild<QLabel *>("lblPreview")->text(), QString("C / T1"));
  }
  void widgetRenderSmoke() {
    FormulaCfgWgt widget;
    widget.setValue(PeakType::PT_T1, PeakType::PT_T2, PeakType::PT_C, FormulaType::P1PlusP2OverP3);
    widget.resize(945, 72); widget.show();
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
    QCOMPARE(analyzer.calcFinalResult(static_cast<PeakType>(0),
        static_cast<PeakType>(1), static_cast<PeakType>(2), FormulaType::P1OverP2), 0.5);
    QCOMPARE(analyzer.calcFinalResult(static_cast<PeakType>(1),
        static_cast<PeakType>(2), static_cast<PeakType>(0), FormulaType::P1PlusP2OverP3), 5.0);
    const std::array<double, 9> expected{{12.0/18, 12, 30, 36, 5, 12.0/36, 12.0/30, 12.0/24, 12.0/18/6}};
    for (int i = 0; i < 9; ++i)
      QCOMPARE(analyzer.calcFinalResult(PeakType::PT_T1, PeakType::PT_T2, PeakType::PT_C,
          static_cast<FormulaType>(i)), expected[i]);
  }
};
QTEST_MAIN(PeakFormulaTest)
#include "PeakFormulaTest.moc"
