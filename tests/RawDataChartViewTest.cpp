#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "widgets/chart/RawDataChartView.h"
#include "widgets/chart/PeakRangeColors.h"
#include <QChart>
#include <QGraphicsItem>
#include <QHelpEvent>
#include <QImage>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLegend>
#include <QLegendMarker>
#include <QValueAxis>
#include <QPainter>
#include <QPointer>
#include <QToolTip>
#include <QtTest>
#include <cmath>
#include <limits>

namespace {
SignalAnalysis gaussian(int method) {
  std::vector<uint16_t> raw(600);
  for (int i = 0; i < 600; ++i)
    raw[i] = uint16_t(
        100 + std::lround(1000 * std::exp(-std::pow((i - 100) / 15.0, 2))));
  SignalAnalyzer analyzer;
  const PeakInfo peak{PeakType::PT_C, 40, 145, 60};
  analyzer.setPeakInfo(&peak, 1);
  analyzer.analyze(raw.data(), raw.size(), PeakAlgor(method));
  return analyzer.analysis();
}
QList<QLineSeries *> waves(QChart *chart) {
  QList<QLineSeries *> result;
  for (auto *series : chart->series())
    if (auto *line = qobject_cast<QLineSeries *>(series))
      result.append(line);
  return result;
}
QChart *chartOf(RawDataChartView &view) {
  return view.findChild<QChartView *>()->chart();
}
QVector<QPointF> pointsFrom(const QJsonArray &array) {
  QVector<QPointF> points;
  for (const auto value : array) {
    const auto point = value.toArray();
    points.append(QPointF(point[0].toDouble(), point[1].toDouble()));
  }
  return points;
}
QColor withAlpha(QColor color, qreal alpha) {
  color.setAlphaF(alpha);
  return color;
}
QImage capture(RawDataChartView &view) {
  QImage image(view.size(), QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::white);
  view.render(&image);
  return image;
}
void verifySolidFillOnTop(RawDataChartView &view, const QBrush &brush,
                          const QPointF &point) {
  auto *chart = chartOf(view);
  const QPoint center = chart->mapToPosition(point).toPoint();
  const QRect probe(center + QPoint(-1, -1), QSize(3, 3));
  const auto lines = waves(chart);
  QVector<QPen> pens;
  for (auto *line : lines)
    pens.append(line->pen());
  view.setCurrentRow(-1);
  for (int row = 0; row < lines.size(); ++row)
    lines[row]->setPen(pens[row]);
  QImage expected = capture(view);
  view.setCurrentRow(0);
  const QImage actual = capture(view);
  // The application's translucent ink must composite over earlier layers.
  // This checks the actual Qt pixel result without requiring opaque vendor ink.
  QPainter painter(&expected);
  painter.fillRect(probe, brush);
  painter.end();
  for (int y = probe.top(); y <= probe.bottom(); ++y)
    for (int x = probe.left(); x <= probe.right(); ++x) {
      const auto a = actual.pixelColor(x, y), e = expected.pixelColor(x, y);
      QVERIFY2(std::abs(a.red() - e.red()) <= 2 &&
                   std::abs(a.green() - e.green()) <= 2 &&
                   std::abs(a.blue() - e.blue()) <= 2,
               "The selected fill was painted below an earlier layer");
    }
}
} // namespace

class RawDataChartViewTest : public QObject {
  Q_OBJECT
private slots:
  void originalExecutableResultsAndChartStyles_data() {
    QTest::addColumn<QJsonObject>("reference");
    QTest::addColumn<QJsonArray>("raw");
    QFile file(QFINDTESTDATA("data/labex_chart_reference.json"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto fixture = QJsonDocument::fromJson(file.readAll()).object();
    QCOMPARE(fixture["schema_version"].toInt(), 1);
    const auto raw = fixture["raw"].toArray();
    const auto cases = fixture["cases"].toArray();
    QCOMPARE(cases.size(), 14);
    for (const auto value : cases) {
      const auto reference = value.toObject();
      QTest::newRow(qPrintable(QString::number(reference["algorithm"].toInt())))
          << reference << raw;
    }
  }
  void originalExecutableResultsAndChartStyles() {
    QFETCH(QJsonObject, reference);
    QFETCH(QJsonArray, raw);
    std::vector<uint16_t> samples;
    for (auto value : raw)
      samples.push_back(uint16_t(value.toInt()));
    const PeakInfo config{PeakType::PT_C, 40, 145, 60};
    const auto algorithm = PeakAlgor(reference["algorithm"].toInt());
    SignalAnalyzer analyzer;
    analyzer.setPeakInfo(&config, 1);
    QVERIFY(analyzer.analyze(samples.data(), samples.size(), algorithm));
    const auto source = reference["calcpeak"].toObject();
    const auto &peak = analyzer.analysis().peaks.front();
    QCOMPARE(peak.resultBits, uint32_t(source["raw_bits"].toDouble()));
    QCOMPARE(peak.geometry.from, uint16_t(source["left"].toInt()));
    QCOMPARE(peak.geometry.to, uint16_t(source["right"].toInt()));
    QCOMPARE(peak.geometry.slope, float(source["vendor_slope"].toDouble()));
    QCOMPARE(peak.geometry.intercept,
             float(source["vendor_intercept"].toDouble()));

    const auto original = reference["chart"].toObject();
    QCOMPARE(original["oracle_backend"].toString(),
             QString("unicorn-original-x86"));
    const auto graphs = original["graphs"].toArray();
    const auto upper = graphs[0].toObject();
    const auto plot = buildRawDataPlot(analyzer.analysis());
    QCOMPARE(plot.peaks.size(), 1);
    const auto &fill = plot.peaks.first();
    QCOMPARE(int(fill.pattern), upper["brush"].toObject()["style"].toInt());
    RawDataChartView view;
    view.setPeakVect({PeakPo(PeakType::PT_C, 40, 145, 60)});
    view.appendRawData(analyzer.analysis());
    view.setCurrentRow(0);
    auto *chart = chartOf(view);
    const auto lines = waves(chart);
    QCOMPARE(lines.size(), 1);
    if (reference["algorithm"].toInt() == 0)
      QCOMPARE(
          lines.first()->pointsVector(),
          pointsFrom(original["scan_graph"].toObject()["points"].toArray()));
    if (fill.hasEndpointMarkers) {
      const qreal halfHeight = plot.maximum / 25;
      const QVector<QPointF> centers{fill.leftMarkerCenter,
                                     fill.rightMarkerCenter};
      QCOMPARE(graphs.size(), 4);
      for (int i = 0; i < centers.size(); ++i)
        QCOMPARE(QVector<QPointF>({centers[i] - QPointF(0, halfHeight),
                                   centers[i] + QPointF(0, halfHeight)}),
                 pointsFrom(graphs[i + 2].toObject()["points"].toArray()));
    } else {
      QCOMPARE(graphs.size(), 2);
    }
    const auto axes = original["axes"].toObject();
    const auto x = axes["x"].toArray();
    const auto y = axes["y"].toArray();
    auto *axisX =
        qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first());
    auto *axisY = qobject_cast<QValueAxis *>(chart->axes(Qt::Vertical).first());
    QCOMPARE(axisX->min(), x[0].toDouble());
    QCOMPARE(axisX->max(), x[1].toDouble());
    QCOMPARE(axisY->min(), y[0].toDouble());
    QCOMPARE(axisY->max(), y[1].toDouble());
  }
  void originalBrushPatterns_data() {
    QTest::addColumn<int>("method");
    QTest::addColumn<int>("pattern");
    // LABExTool0.exe 0x45f17e..0x45f1f3, not inferred from algorithm names.
    const int patterns[] = {12, 14, 1,  11, 12, 14, 11,
                            12, 14, 11, 11, 11, 11, 11};
    for (int method = 0; method < 14; ++method)
      QTest::newRow(qPrintable(QString::number(method)))
          << method << patterns[method];
  }
  void originalBrushPatterns() {
    QFETCH(int, method);
    QFETCH(int, pattern);
    const auto analysis = gaussian(method);
    QVERIFY(analysis.complete);
    const auto plot = buildRawDataPlot(analysis);
    QCOMPARE(plot.peaks.size(), 1);
    QCOMPARE(int(plot.peaks.first().pattern), pattern);
  }
  void areaUsesRawWaveformAndCalculatedBaseline() {
    const auto analysis = gaussian(9);
    const auto plot = buildRawDataPlot(analysis);
    QCOMPARE(plot.peaks.size(), 1);
    const auto &area = plot.peaks.first();
    QCOMPARE(area.waveform.first(), QPointF(88, analysis.raw[88]));
    QCOMPARE(area.waveform.last(), QPointF(111, analysis.raw[111]));
    const auto &peak = analysis.peaks.front();
    QCOMPARE(area.baseline.p1(),
             QPointF(88, peak.baselineSlope * 88 + peak.baselineIntercept));
    QCOMPARE(area.baseline.p2(),
             QPointF(111, peak.baselineSlope * 111 + peak.baselineIntercept));
  }
  void displayBoundsFollowCalculationContributors_data() {
    QTest::addColumn<int>("method");
    QTest::addColumn<int>("left");
    QTest::addColumn<int>("right");
    QTest::newRow("regular-area") << 10 << 88 << 112;
    QTest::newRow("peak-valley") << 11 << 40 << 160;
    QTest::newRow("reference-area") << 12 << 88 << 112;
  }
  void displayBoundsFollowCalculationContributors() {
    QFETCH(int, method);
    QFETCH(int, left);
    QFETCH(int, right);
    const auto analysis = gaussian(method);
    const auto plot = buildRawDataPlot(analysis);
    QCOMPARE(plot.peaks.size(), 1);
    QCOMPARE(plot.peaks.first().waveform.first(),
             QPointF(left, analysis.raw[size_t(left)]));
    QCOMPARE(plot.peaks.first().waveform.size(), right - left + 1);
  }
  void method13DisplaysItsCalculatedBaseline() {
    const auto analysis = gaussian(13);
    QVERIFY(analysis.peaks.front().hasBaseline);
    QVERIFY(analysis.peaks.front().baselineIntercept > 0);
    QCOMPARE(analysis.peaks.front().geometry.slope, 0.0f);
    QCOMPARE(analysis.peaks.front().geometry.intercept, 0.0f);
    const auto plot = buildRawDataPlot(analysis);
    QCOMPARE(plot.peaks.size(), 1);
    QCOMPARE(plot.peaks.first().waveform.first(),
             QPointF(71, analysis.raw[71]));
    QCOMPARE(plot.peaks.first().baseline, QLineF(71, 110, 130, 110));
  }
  void unorderedTraceKeepsRepeatedCountAndDoesNotFillGaps() {
    auto analysis = gaussian(11);
    auto &trace = analysis.peaks.front().trace;
    trace.sampleIndices = {100, 99, 100, 102};
    trace.samples = {1100, 1096, 1100, 1082};
    trace.divisor = 4;
    const auto plot = buildRawDataPlot(analysis);
    QCOMPARE(plot.peaks.size(), 1);
    const auto &peak = plot.peaks.front();
    QCOMPARE(peak.waveform,
             QVector<QPointF>({{99, 1096}, {100, 1100}, {102, 1082}}));
    QCOMPARE(peak.sampleCount, 4);
    QCOMPARE(peak.divisor, 4.0);
    QVERIFY(peak.positiveArea.contains(QPointF(99.5, 500)));
    QVERIFY(!peak.positiveArea.contains(QPointF(101, 500)));
  }
  void applicationColorsWithOriginalAxesAndConfigurationBoundaries() {
    RawDataChartView view;
    view.setPointCount(600);
    view.setPeakVect({PeakPo(PeakType::PT_C, 40, 145, 60)});
    view.appendRawData(gaussian(0));
    view.appendRawData(gaussian(0));
    view.setCurrentRow(0);
    auto *chart = chartOf(view);
    const auto lines = waves(chart);
    QCOMPARE(lines.size(), 2);
    QCOMPARE(lines[0]->pen().color(), QColor("#60c9e8"));
    QCOMPARE(lines[1]->pen().color(), withAlpha(QColor("#7797a5"), 0.45));
    QCOMPARE(lines[0]->pen().widthF(), 1.0);
    auto *x = qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first());
    auto *y = qobject_cast<QValueAxis *>(chart->axes(Qt::Vertical).first());
    QCOMPARE(x->min(), 0.0);
    QCOMPARE(x->max(), 599.0);
    QCOMPARE(y->min(), 0.0);
    QCOMPARE(y->max(), 1320.0);
    QCOMPARE(chart->series().size(), 2);
  }
  void originalZeroAndEmptyScansKeepDefaultScale() {
    RawDataChartView view;
    auto *chart = chartOf(view);
    auto *y = qobject_cast<QValueAxis *>(chart->axes(Qt::Vertical).first());
    QCOMPARE(y->max(), 312000.0);
    SignalAnalysis zero;
    zero.raw.assign(600, 0);
    view.appendRawData(zero);
    QCOMPARE(y->max(), 312000.0);
    view.removeAllRawData();
    QCOMPARE(y->max(), 312000.0);
  }
  void method2MarkersUseOriginalCentersAndGlobalMaximum() {
    const auto analysis = gaussian(2);
    const auto &geometry = analysis.peaks.front().geometry;
    const auto plot = buildRawDataPlot(analysis);
    QVERIFY(plot.peaks.first().hasEndpointMarkers);
    QCOMPARE(plot.peaks.first().leftMarkerCenter,
             QPointF(geometry.from, analysis.raw[geometry.from]));
    QCOMPARE(plot.peaks.first().rightMarkerCenter,
             QPointF(geometry.to, analysis.raw[geometry.from]));
  }
  void invalidTraceLeavesTheRawWaveformVisible() {
    auto analysis = gaussian(9);
    analysis.peaks.front().trace.sampleIndices.back() = 605;
    const auto plot = buildRawDataPlot(analysis);
    QVERIFY(plot.peaks.isEmpty());
    QCOMPARE(plot.waveform.size(), 600);
  }
  void singleNonpositiveSampleKeepsItsBaselineWithoutAFill() {
    auto analysis = gaussian(9);
    auto &peak = analysis.peaks.front();
    peak.trace.sampleIndices = {100};
    peak.trace.samples = {-1000};
    peak.baselineSlope = 1;
    peak.baselineIntercept = 2000;
    const auto plot = buildRawDataPlot(analysis);
    QCOMPARE(plot.peaks.size(), 1);
    QCOMPARE(plot.peaks.front().waveform,
             QVector<QPointF>({QPointF(100, 1100)}));
    QCOMPARE(plot.peaks.front().baseline, QLineF(100, 2100, 100, 2100));
    QVERIFY(plot.peaks.front().positiveArea.isEmpty());
    QVERIFY(!plot.peaks.front().hasEndpointMarkers);
    peak.baselineSlope = std::numeric_limits<float>::quiet_NaN();
    QVERIFY(buildRawDataPlot(analysis).peaks.isEmpty());
    analysis.algorithm = PeakAlgor(99);
    QVERIFY(buildRawDataPlot(analysis).peaks.isEmpty());
    QVERIFY(!buildRawDataPlot(analysis).waveform.isEmpty());
  }
  void missingPeakDoesNotFillTheFallbackRange() {
    std::vector<uint16_t> raw(600);
    for (int i = 0; i < 600; ++i)
      raw[size_t(i)] = uint16_t(100 + i);
    SignalAnalyzer analyzer;
    const PeakInfo peak{PeakType::PT_C, 40, 145, 60};
    analyzer.setPeakInfo(&peak, 1);
    QVERIFY(analyzer.analyze(raw.data(), raw.size(), PeakAlgor(13)));
    QCOMPARE(analyzer.analysis().peaks.front().peakIndex, -1);
    QCOMPARE(analyzer.analysis().peaks.front().result, 0.0);
    const auto plot = buildRawDataPlot(analyzer.analysis());
    QVERIFY(plot.peaks.isEmpty());
    QCOMPARE(plot.waveform.size(), 600);
  }
  void fillBelowBaselineIsLimitedToSignedSum() {
    SignalAnalysis analysis;
    analysis.raw.assign(200, 100);
    analysis.raw[99] = 400;
    analysis.raw[101] = 400;
    analysis.complete = true;
    PeakAnalysis peak;
    peak.calculated = true;
    peak.hasBaseline = true;
    peak.baselineIntercept = 200;
    peak.geometry.from = 99;
    peak.geometry.to = 101;
    peak.geometry.intercept = 200;
    peak.trace.sampleIndices = {99, 100, 101};
    peak.trace.samples = {200, -100, 200};
    peak.result = 300.0;
    analysis.peaks = {peak};

    RawDataChartView view;
    view.resize(820, 380);
    view.applyTheme(ThemeMode::VsLight);
    view.show();
    QCoreApplication::processEvents();
    auto *chart = chartOf(view);
    for (const auto method : {PeakAlgor::PCM_HighestPeakArea,
                              PeakAlgor::PCM_HighestSumMinusBaseline}) {
      analysis.algorithm = method;
      view.replaceRawData({analysis});
      qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first())
          ->setRange(98, 102);
      view.setCurrentRow(-1);
      const QImage before = capture(view);
      view.setCurrentRow(0);
      const QImage after = capture(view);
      const QPoint probe = chart->mapToPosition(QPointF(100, 150)).toPoint();
      const QRect sample(probe - QPoint(3, 3), QSize(7, 7));
      QCOMPARE(after.copy(sample) != before.copy(sample),
               method == PeakAlgor::PCM_HighestSumMinusBaseline);
    }
  }
  void filledPeakShowsCalculationDetailsOnHover() {
    RawDataChartView view;
    view.resize(820, 380);
    view.appendRawData(gaussian(10));
    view.setCurrentRow(0);
    view.show();
    QCoreApplication::processEvents();
    auto *chartView = view.findChild<QChartView *>();
    const auto point = chartView->chart()->mapToPosition(QPointF(100, 700));
    const QPoint pos =
        chartView->mapFromScene(chartView->chart()->mapToScene(point));
    auto *viewport = chartView->viewport();
    QHelpEvent event(QEvent::ToolTip, pos, viewport->mapToGlobal(pos));
    QCoreApplication::sendEvent(viewport, &event);
    const QString tip = QToolTip::text();
    QVERIFY(tip.contains(QStringLiteral("取点数：25")));
    QVERIFY(tip.contains(QStringLiteral("除数：24")));
    QVERIFY(tip.contains(QStringLiteral("信号：")));
    view.setCurrentRow(-1);
    QTRY_VERIFY(!QToolTip::isVisible());
  }
  void selectionLegendThemeAndDeletionKeepLayersTogether() {
    RawDataChartView view;
    view.appendRawData(gaussian(0));
    view.appendRawData(gaussian(2));
    view.show();
    QCoreApplication::processEvents();
    auto *chart = chartOf(view);
    auto lines = waves(chart);
    view.setCurrentRow(0);
    QCOMPARE(lines[0]->pen().color(), QColor("#60c9e8"));
    auto *legend = chart->legend()->markers(lines[0]).first();
    QVERIFY(QMetaObject::invokeMethod(legend, "clicked", Qt::DirectConnection));
    QVERIFY(!lines[0]->isVisible());
    for (auto theme : {ThemeMode::VsLight, ThemeMode::VsDark}) {
      view.applyTheme(theme);
      QCoreApplication::processEvents();
      QVERIFY(legend->isVisible());
      QVERIFY(legend->labelBrush().color().alphaF() < 0.5);
    }
    QVERIFY(QMetaObject::invokeMethod(legend, "clicked", Qt::DirectConnection));
    QVERIFY(lines[0]->isVisible());
    view.setCurrentRow(1);
    QPointer<QLineSeries> removed = lines[0];
    view.removeOneRawData(0);
    QVERIFY(removed.isNull());
    QCOMPARE(chart->series().size(), 1);
    QCOMPARE(lines[1]->pen().color(), QColor("#60c9e8"));
    QCOMPARE(chart->legend()->markers(lines[1]).first()->label(), QString("1"));
    view.setCurrentRow(-1);
    QTest::qWait(1);
    view.removeAllRawData();
    QVERIFY(chart->series().isEmpty());
    view.appendRawData(gaussian(7));
    view.setCurrentRow(0);
    QTest::qWait(1);
    QCOMPARE(chart->series().size(), 1);
  }
  void selectedFillIsRenderedAboveAllRawScans() {
    RawDataChartView view;
    view.resize(820, 380);
    view.applyTheme(ThemeMode::VsLight);
    view.appendRawData(gaussian(2));
    SignalAnalysis other;
    other.raw.assign(600, 800);
    view.appendRawData(other);
    view.setCurrentRow(0);
    auto *chart = chartOf(view);
    qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first())
        ->setRange(20, 170);
    view.show();
    QCoreApplication::processEvents();
    verifySolidFillOnTop(view,
                         QBrush(withAlpha(PeakRangeColors::color(0), 0.36)),
                         QPointF(100, 800));
  }
  void laterPeakFillCoversEarlierPeakEndpointMarkers() {
    auto analysis = gaussian(2);
    const auto traceBetween = [&](std::size_t left, std::size_t right) {
      auto peak = analysis.peaks.front();
      peak.trace.sampleIndices.clear();
      peak.trace.samples.clear();
      for (std::size_t i = left; i <= right; ++i) {
        peak.trace.sampleIndices.push_back(i);
        peak.trace.samples.push_back(analysis.raw[i] - peak.baselineIntercept -
                                     i * peak.baselineSlope);
      }
      return peak;
    };
    const auto first = traceBetween(80, 100);
    auto second = traceBetween(90, 110);
    second.config.type = PeakType::PT_T1;
    analysis.peaks = {first, second};
    RawDataChartView view;
    view.resize(820, 380);
    view.applyTheme(ThemeMode::VsLight);
    view.appendRawData(analysis);
    view.setCurrentRow(0);
    auto *chart = chartOf(view);
    qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first())
        ->setRange(20, 170);
    view.show();
    QCoreApplication::processEvents();
    // Compare the overlapping pixel with the first channel alone, then
    // composite the later channel's brush over its earlier endpoint marker.
    auto firstOnly = analysis;
    firstOnly.peaks = {first};
    view.replaceRawData({firstOnly});
    QImage expected = capture(view);
    view.replaceRawData({analysis});
    const QImage actual = capture(view);
    const QPoint center =
        chart->mapToPosition(QPointF(100, analysis.raw[80])).toPoint();
    QPainter painter(&expected);
    painter.fillRect(QRect(center - QPoint(1, 1), QSize(3, 3)),
                     withAlpha(PeakRangeColors::color(1), 0.36));
    painter.end();
    for (int y = center.y() - 1; y <= center.y() + 1; ++y)
      for (int x = center.x() - 1; x <= center.x() + 1; ++x) {
        const auto a = actual.pixelColor(x, y), e = expected.pixelColor(x, y);
        QVERIFY(std::abs(a.red() - e.red()) <= 2 &&
                std::abs(a.green() - e.green()) <= 2 &&
                std::abs(a.blue() - e.blue()) <= 2);
      }
  }
  void rangeRefreshKeepsOriginalLayerOrderAndOneLegendPerScan() {
    RawDataChartView view;
    view.appendRawData(gaussian(2));
    view.appendRawData(gaussian(9));
    view.setCurrentRow(0);
    view.setPeakVect({PeakPo(PeakType::PT_C, 40, 145, 60)});
    view.setPeakVect({PeakPo(PeakType::PT_C, 41, 146, 60)});
    view.show();
    QCoreApplication::processEvents();
    auto *chart = chartOf(view);
    int visibleLegends = 0;
    for (auto *marker : chart->legend()->markers())
      visibleLegends += marker->isVisible() ? 1 : 0;
    QCOMPARE(chart->series().size(), 2);
    QCOMPARE(visibleLegends, 2);
  }
  void measuredRangeEditThenRebuildSurvivesTheNextPaint() {
    RawDataChartView view;
    view.resize(820, 380);
    view.appendRawData(gaussian(2));
    view.show();
    QTest::qWait(1);
    view.setCurrentRow(0);
    QTest::qWait(1);
    // This is the original crash sequence: changing ranges detached the wave,
    // then rebuilding cached data deleted it before its old graphics item died.
    view.setPeakVect({PeakPo(PeakType::PT_C, 41, 146, 60)});
    view.removeAllRawData();
    view.appendRawData(gaussian(9));
    QTest::qWait(1);
    capture(view);
    QCOMPARE(chartOf(view)->series().size(), 1);
  }
  void recomputationKeepsWavesLegendsVisibilityAndSelection() {
    RawDataChartView view;
    view.resize(820, 380);
    view.appendRawData(gaussian(2));
    view.appendRawData(gaussian(9));
    view.setCurrentRow(0);
    view.show();
    QTest::qWait(1);
    auto *chart = chartOf(view);
    const auto originalWaves = waves(chart);
    QPointer<QLegendMarker> first =
        chart->legend()->markers(originalWaves[0]).first();
    QPointer<QLegendMarker> second =
        chart->legend()->markers(originalWaves[1]).first();
    QVERIFY(QMetaObject::invokeMethod(second, "clicked", Qt::DirectConnection));
    const int graphicsCount = chart->childItems().size();
    for (int i = 0; i < 28; ++i) {
      view.setPeakVect({PeakPo(PeakType::PT_C, 40 + i, 145 + i, 60)});
      view.replaceRawData({gaussian(i % 14), gaussian((i + 1) % 14)});
      view.applyTheme(i % 2 ? ThemeMode::VsDark : ThemeMode::VsLight);
      QTest::qWait(1);
      QCOMPARE(waves(chart), originalWaves);
      QCOMPARE(chart->legend()->markers(originalWaves[0]).first(),
               first.data());
      QCOMPARE(chart->legend()->markers(originalWaves[1]).first(),
               second.data());
      QVERIFY(!originalWaves[1]->isVisible());
      QCOMPARE(originalWaves[0]->pen().color(),
               QColor(i % 2 ? "#60c9e8" : "#29add3"));
      QCOMPARE(chart->childItems().size(), graphicsCount);
      QCOMPARE(chart->legend()->markers().size(), 2);
    }
    view.removeOneRawData(0);
    QVERIFY(first.isNull());
    QVERIFY(second);
    QTest::qWait(1);
    for (int i = 0; i < 12; ++i) {
      view.appendRawData(gaussian(i % 14));
      view.setCurrentRow(1);
      view.setPeakVect({PeakPo(PeakType::PT_C, 42, 147, 60)});
      view.removeOneRawData(1);
      QTest::qWait(1);
      capture(view);
    }
    view.removeAllRawData();
    QTest::qWait(1);
    QVERIFY(chart->series().isEmpty());
    QVERIFY(second.isNull());
  }
  void rangesFillTheWholePlotWithStripColors() {
    RawDataChartView view;
    view.resize(820, 380);
    auto *chart = chartOf(view);
    for (auto *axis : chart->axes()) {
      axis->setGridLineVisible(false);
      axis->setMinorGridLineVisible(false);
    }
    view.show();
    QTest::qWait(1);
    for (auto theme : {ThemeMode::VsDark, ThemeMode::VsLight}) {
      view.applyTheme(theme);
      view.setPeakVect({});
      const QImage empty = capture(view);
      view.setPeakVect({PeakPo(PeakType::PT_T1, 100, 300, 60)});
      const QImage actual = capture(view);
      const QRectF plot = chart->plotArea();
      const auto *axisX =
          qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first());
      const int x = plot.left() + plot.width() * (200 - axisX->min()) /
                                      (axisX->max() - axisX->min());
      QColor color = PeakRangeColors::color(1);
      color.setAlpha(theme == ThemeMode::VsDark ? 34 : 44);
      QImage expected = empty;
      QPainter painter(&expected);
      painter.fillRect(expected.rect(), color);
      painter.end();
      for (const int y : {int(plot.top()) + 5, int(plot.center().y()),
                          int(plot.bottom()) - 5})
        QCOMPARE(actual.pixelColor(x, y), expected.pixelColor(x, y));
      QVERIFY(chart->series().isEmpty());
    }
    int plotLayers = 0;
    for (auto *item : chart->childItems())
      if (item->boundingRect() == chart->plotArea()) {
        QCOMPARE(item->acceptedMouseButtons(), Qt::MouseButtons(Qt::NoButton));
        QVERIFY(!item->acceptHoverEvents());
        ++plotLayers;
      }
    QCOMPARE(plotLayers, 2);
  }
  void renderedChannels_data() { originalBrushPatterns_data(); }
  void renderedChannels() {
    QFETCH(int, method);
    QFETCH(int, pattern);
    RawDataChartView view;
    view.resize(820, 380);
    view.applyTheme(ThemeMode::VsLight);
    view.appendRawData(gaussian(method));
    view.setCurrentRow(0);
    auto *chart = chartOf(view);
    chart->setTitle(QString("LABEx %1 / Brush %2").arg(method).arg(pattern));
    qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first())
        ->setRange(20, 170);
    view.show();
    QCoreApplication::processEvents();
    QImage image(view.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    view.render(&image);
    const auto peakInk = [](QColor color) {
      return color.blue() > color.red() + 8 && color.green() > color.red() + 4;
    };
    const auto regionInkCount = [&](QPointF dataPoint) {
      const QPoint center = chart->mapToPosition(dataPoint).toPoint();
      int count = 0;
      for (int y = center.y() - 4; y <= center.y() + 4; ++y)
        for (int x = center.x() - 4; x <= center.x() + 4; ++x)
          if (image.rect().contains(x, y) && peakInk(image.pixelColor(x, y)))
            ++count;
      return count;
    };
    QVERIFY(regionInkCount(QPointF(100, 650)) > 0);
    if (method == 2 || method == 3 || method == 6 || method == 9 ||
        method == 10 || method == 12 || method == 13)
      QCOMPARE(regionInkCount(QPointF(100, 50)), 0);
    if (pattern != int(Qt::SolidPattern))
      QVERIFY(regionInkCount(QPointF(100, 650)) < 81);
  }
};

QTEST_MAIN(RawDataChartViewTest)
#include "RawDataChartViewTest.moc"
