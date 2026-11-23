#include <QtTest>

#include <QApplication>
#include <QChartView>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QLabel>
#include <QLineSeries>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTableWidget>
#include <cmath>

#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "widgets/dialog/SegmentConfigDlg.h"

class SegmentConfigDlgTest : public QObject {
  Q_OBJECT

private slots:
  void usesDesignerLayoutAndReflows();
  void changesSegmentCountAndBreakpoints();
  void showsSegmentR_data();
  void showsSegmentR();
  void supportsTwelveSegmentsWithEnoughPoints();
  void cubicSplineIsPiecewiseCubic();
  void splineCanUseOneCubicSegment();
  void polynomialDegreeAndGlobalMode();
  void restoresManualSplineBreakpoints();
  void splineManualPreviewMatchesFittedModel();
};

void SegmentConfigDlgTest::usesDesignerLayoutAndReflows() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  const std::vector<double> y{5, 25, 55, 105, 155, 255};
  SegmentConfigDlg dlg(calibfit::FittingAlgo::MultiLine, x, y, {}, false,
                       ThemeMode::VsLight);
  dlg.show();
  QApplication::processEvents();

  const auto *chart = dlg.findChild<QChartView *>("chartPreview");
  const auto *panel = dlg.findChild<QWidget *>("groupSegments");
  const auto *table = dlg.findChild<QTableWidget *>("tableBreakpoints");
  QVERIFY(chart);
  QVERIFY(panel);
  QVERIFY(table);
  QVERIFY(chart->width() >= 460);
  QVERIFY(panel->width() > 0);
  QCOMPARE(table->rowCount(), 1);
  QVERIFY(table->cellWidget(0, 1));
}

void SegmentConfigDlgTest::changesSegmentCountAndBreakpoints() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  const std::vector<double> y{5, 25, 55, 105, 155, 255};
  for (auto algo :
       {calibfit::FittingAlgo::MultiLine, calibfit::FittingAlgo::Poly,
        calibfit::FittingAlgo::SplineCubic}) {
    SegmentConfigDlg dlg(algo, x, y, {}, false, ThemeMode::VsDark);
    auto *count = dlg.findChild<QComboBox *>("comboSegmentCount");
    auto *breakpoints = dlg.findChild<QTableWidget *>("tableBreakpoints");
    auto *ranges = dlg.findChild<QTableWidget *>("tableRanges");
    auto *buttons = dlg.findChild<QDialogButtonBox *>("buttonBox");
    QVERIFY(count);
    QVERIFY(breakpoints);
    QVERIFY(ranges);
    QVERIFY(buttons);
    QVERIFY(buttons->button(QDialogButtonBox::Ok));
    QVERIFY(buttons->button(QDialogButtonBox::Cancel));
    QVERIFY(!buttons->button(QDialogButtonBox::RestoreDefaults));

    QCOMPARE(count->count(), 12);
    QCOMPARE(count->itemText(0), QStringLiteral("1"));
    QCOMPARE(count->itemText(11), QStringLiteral("12"));
    QVERIFY(!count->model()->index(11, 0).flags().testFlag(Qt::ItemIsEnabled));
    count->setCurrentIndex(count->findText(QStringLiteral("3")));
    QCOMPARE(breakpoints->rowCount(), 2);
    QCOMPARE(ranges->rowCount(), 3);
    QVERIFY(breakpoints->cellWidget(0, 1));
    QVERIFY(breakpoints->cellWidget(1, 1));

    count->setCurrentIndex(count->findText(QStringLiteral("2")));
    QCOMPARE(breakpoints->rowCount(), 1);
    QCOMPARE(ranges->rowCount(), 2);
    QCOMPARE(dlg.breakpoints().size(), size_t(1));

    const auto *ok = buttons->button(QDialogButtonBox::Ok);
    QVERIFY(ok);
  }
}

void SegmentConfigDlgTest::showsSegmentR_data() {
  QTest::addColumn<std::vector<double>>("x");
  QTest::addColumn<std::vector<double>>("y");
  QTest::addColumn<int>("knotIndex");
  QTest::addColumn<int>("leftCount");
  QTest::addColumn<QString>("leftR");
  QTest::addColumn<QString>("rightR");

  // At knot 3, these samples fit continuous lines with slopes 3 and 5.
  const std::vector<double> x{0, 1, 2, 3, 4, 5};
  const std::vector<double> y{2.5, 4, 8.5, 12, 14, 22};
  QTest::newRow("exact breakpoint")
      << x << y << 3 << 3 << QStringLiteral("0.960769")
      << QStringLiteral("0.944911");
  QTest::newRow("one-point segment")
      << x << y << 1 << 1 << QStringLiteral("N/A")
      << QStringLiteral("0.977621");
  QTest::newRow("constant response")
      << std::vector<double>{0, 1, 2, 3, 4, 5, 6}
      << std::vector<double>{0.1, 0.1, 0.1, 0.3, 0.5, 0.8, 1.1} << 3 << 3
      << QStringLiteral("N/A") << QStringLiteral("0.992902");
  // The stored float breakpoint is above the sample at concentration 0.1.
  QTest::newRow("rounded breakpoint")
      << std::vector<double>{0, 0.05, 0.1, 0.2, 0.3, 0.4}
      << std::vector<double>{0, 1, 3, 4, 6, 8} << 2 << 3
      << QStringLiteral("0.975664") << QStringLiteral("0.989849");
}

void SegmentConfigDlgTest::showsSegmentR() {
  QFETCH(std::vector<double>, x);
  QFETCH(std::vector<double>, y);
  QFETCH(int, knotIndex);
  QFETCH(int, leftCount);
  QFETCH(QString, leftR);
  QFETCH(QString, rightR);

  SegmentConfigDlg dlg(calibfit::FittingAlgo::MultiLine, x, y, {}, false,
                       ThemeMode::VsLight);
  auto *breakpoints = dlg.findChild<QTableWidget *>("tableBreakpoints");
  auto *ranges = dlg.findChild<QTableWidget *>("tableRanges");
  QVERIFY(breakpoints && ranges);
  auto *knot = qobject_cast<QComboBox *>(breakpoints->cellWidget(0, 1));
  QVERIFY(knot);
  const int option = knot->findData(knotIndex);
  QVERIFY(option >= 0);
  knot->setCurrentIndex(option);

  QCOMPARE(ranges->rowCount(), 2);
  QCOMPARE(ranges->columnCount(), 4);
  const auto *model = ranges->model();
  QCOMPARE(model->index(0, 2).data().toString(), QString::number(leftCount));
  QCOMPARE(model->index(1, 2).data().toString(),
           QString::number(int(x.size()) - leftCount));
  QCOMPARE(model->index(0, 3).data().toString(), leftR);
  QCOMPARE(model->index(1, 3).data().toString(), rightR);
}

void SegmentConfigDlgTest::supportsTwelveSegmentsWithEnoughPoints() {
  std::vector<double> x, y;
  for (int i = 0; i < 16; ++i) {
    x.push_back(i * 10.0);
    y.push_back(i * 15.0 + 2.0);
  }
  for (const auto algo :
       {calibfit::FittingAlgo::MultiLine, calibfit::FittingAlgo::Poly,
        calibfit::FittingAlgo::SplineCubic}) {
    SegmentConfigDlg dlg(algo, x, y, {}, false, ThemeMode::VsLight);
    auto *count = dlg.findChild<QComboBox *>("comboSegmentCount");
    auto *knots = dlg.findChild<QTableWidget *>("tableBreakpoints");
    auto *ranges = dlg.findChild<QTableWidget *>("tableRanges");
    QVERIFY(count && knots && ranges);
    const int index = count->findText(QStringLiteral("12"));
    QVERIFY(index >= 0);
    QVERIFY(
        count->model()->index(index, 0).flags().testFlag(Qt::ItemIsEnabled));
    count->setCurrentIndex(index);
    QCOMPARE(count->currentText(), QStringLiteral("12"));
    QCOMPARE(knots->rowCount(), 11);
    QCOMPARE(ranges->rowCount(), 12);
    QCOMPARE(dlg.breakpoints().size(), size_t(11));
  }
}

void SegmentConfigDlgTest::polynomialDegreeAndGlobalMode() {
  const std::vector<double> x{0, 1, 2,  3,  4,  5,  6,  7,
                              8, 9, 10, 11, 12, 13, 14, 15};
  std::vector<double> y;
  for (double v : x)
    y.push_back(2 + 3 * v + 0.04 * v * v);
  SegmentConfigDlg dlg(calibfit::FittingAlgo::Poly, x, y, {}, false,
                       ThemeMode::VsLight);
  auto *count = dlg.findChild<QComboBox *>("comboSegmentCount");
  auto *degree = dlg.findChild<QComboBox *>("comboDegree");
  auto *breaks = dlg.findChild<QTableWidget *>("tableBreakpoints");
  QVERIFY(count && degree && breaks);
  QCOMPARE(count->currentText(), QStringLiteral("1"));
  QCOMPARE(dlg.breakpoints().size(), size_t(0));
  QCOMPARE(degree->currentText(), QStringLiteral("2"));
  degree->setCurrentIndex(degree->findText(QStringLiteral("5")));
  QCOMPARE(dlg.degree(), unsigned(5));
  QVERIFY(!count->model()
               ->index(count->findText(QStringLiteral("12")), 0)
               .flags()
               .testFlag(Qt::ItemIsEnabled));
  count->setCurrentIndex(count->findText(QStringLiteral("2")));
  QCOMPARE(dlg.breakpoints().size(), size_t(1));
}

void SegmentConfigDlgTest::restoresManualSplineBreakpoints() {
  const std::vector<double> x{0, 10, 20, 30, 40, 50};
  const std::vector<double> y{1, 11, 21, 31, 41, 51};
  SegmentConfigDlg dlg(calibfit::FittingAlgo::SplineCubic, x, y, {20.0, 40.0},
                       true, ThemeMode::VsLight);
  auto *count = dlg.findChild<QComboBox *>("comboSegmentCount");
  auto *table = dlg.findChild<QTableWidget *>("tableBreakpoints");
  auto *ranges = dlg.findChild<QTableWidget *>("tableRanges");
  QVERIFY(count && table && ranges);
  QCOMPARE(count->currentText(), QStringLiteral("3"));
  QVERIFY(dlg.breakpoints() == (std::vector<double>{20.0, 40.0}));
  QCOMPARE(table->rowCount(), 2);
  QCOMPARE(ranges->rowCount(), 3);
}

void SegmentConfigDlgTest::splineManualPreviewMatchesFittedModel() {
  const std::vector<double> x{0, 1, 2, 3, 4, 5};
  const std::vector<double> y{1, 6.4, 12.6, 19.6, 27.4, 36};
  SegmentConfigDlg dlg(calibfit::FittingAlgo::SplineCubic, x, y, {2.0}, true,
                       ThemeMode::VsLight);
  QVERIFY(dlg.breakpoints() == (std::vector<double>{2.0}));
  auto *chartView = dlg.findChild<QChartView *>();
  QVERIFY(chartView && chartView->chart());
  const auto series = chartView->chart()->series();
  QVERIFY(!series.isEmpty());
  auto *curve = qobject_cast<QLineSeries *>(series.first());
  QVERIFY(curve && curve->count() > 126);
  calibfit::PcModelAdapter expected;
  expected.setDomain(x.front(), x.back());
  QVERIFY(expected.fit(calibfit::FittingAlgo::SplineCubic, x, y, {2.0}));
  const QPointF sampled = curve->at(126);
  QVERIFY(std::abs(sampled.y() - expected.forward(sampled.x())) < 1e-5);
}

void SegmentConfigDlgTest::splineCanUseOneCubicSegment() {
  const std::vector<double> x{0, 1, 2, 3, 4, 5};
  std::vector<double> y;
  for (double v : x)
    y.push_back(1 + 2 * v + .3 * v * v + .01 * v * v * v);
  SegmentConfigDlg dlg(calibfit::FittingAlgo::SplineCubic, x, y, {}, false,
                       ThemeMode::VsLight);
  auto *count = dlg.findChild<QComboBox *>("comboSegmentCount");
  auto *breaks = dlg.findChild<QTableWidget *>("tableBreakpoints");
  auto *ranges = dlg.findChild<QTableWidget *>("tableRanges");
  auto *buttons = dlg.findChild<QDialogButtonBox *>("buttonBox");
  QVERIFY(count && breaks && ranges && buttons);
  const int one = count->findText(QStringLiteral("1"));
  QVERIFY(one >= 0);
  QVERIFY(count->model()->index(one, 0).flags().testFlag(Qt::ItemIsEnabled));
  QCOMPARE(count->currentText(), QStringLiteral("1"));
  QVERIFY(dlg.breakpoints().empty());
  QCOMPARE(breaks->rowCount(), 0);
  QCOMPARE(ranges->rowCount(), 1);
  QVERIFY(buttons->button(QDialogButtonBox::Ok)->isEnabled());

  count->setCurrentIndex(count->findText(QStringLiteral("2")));
  QCOMPARE(dlg.breakpoints().size(), size_t(1));
  count->setCurrentIndex(one);
  QVERIFY(dlg.breakpoints().empty());
  QCOMPARE(ranges->rowCount(), 1);

  // A cubic with four points permits one span but not two.
  SegmentConfigDlg four(calibfit::FittingAlgo::SplineCubic, {0, 1, 2, 3},
                        {1, 3, 6, 10}, {}, false, ThemeMode::VsLight);
  auto *shortCount = four.findChild<QComboBox *>("comboSegmentCount");
  QVERIFY(shortCount);
  const int two = shortCount->findText(QStringLiteral("2"));
  QVERIFY(two >= 0);
  QVERIFY(!shortCount->model()
               ->index(two, 0)
               .flags()
               .testFlag(Qt::ItemIsEnabled));
}

void SegmentConfigDlgTest::cubicSplineIsPiecewiseCubic() {
  const std::vector<double> x{0, 10, 20, 30, 40};
  const std::vector<double> y{1, 11, 21, 31, 41};
  SegmentConfigDlg dlg(calibfit::FittingAlgo::SplineCubic, x, y, {}, false,
                       ThemeMode::VsLight);
  const auto *description = dlg.findChild<QLabel *>("lblDescription");
  QVERIFY(description);
  QVERIFY(description->text().contains(QStringLiteral("三次回归样条")));
}

QTEST_MAIN(SegmentConfigDlgTest)
#include "SegmentConfigDlgTest.moc"
