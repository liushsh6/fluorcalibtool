#include <QtTest>

#include <QApplication>
#include <QDialogButtonBox>
#include <QFrame>
#include <QGroupBox>
#include <QPushButton>
#include <QComboBox>
#include <QChartView>
#include <QLineSeries>
#include <cmath>
#include <QStandardItemModel>
#include <QTableWidget>
#include <QLabel>

#include "widgets/page/SegmentFitStatus.h"

#include "widgets/dialog/SegmentConfigDlg.h"
#include "database/calibfit/iface/ModelAdapters.hpp"

class SegmentConfigDlgTest : public QObject {
  Q_OBJECT

private slots:
  void usesDesignerLayoutAndReflows();
  void changesSegmentCountAndBreakpoints();
  void supportsTwelveSegmentsWithEnoughPoints();
  void cubicSplineIsPiecewiseCubic();
  void distinguishesFittingStates();
  void polynomialDegreeAndGlobalMode();
  void restoresManualSplineBreakpoints();
  void splineManualPreviewMatchesFittedModel();
};

void SegmentConfigDlgTest::usesDesignerLayoutAndReflows() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  const std::vector<double> y{5, 25, 55, 105, 155, 255};
  SegmentConfigDlg dlg(calibfit::FittingAlgo::MultiLine, x, y, {},
                       false, ThemeMode::VsLight);
  dlg.show();
  QApplication::processEvents();

  const auto *chart = dlg.findChild<QFrame *>("frameChart");
  const auto *segments = dlg.findChild<QGroupBox *>("groupSegments");
  const auto *ranges = dlg.findChild<QGroupBox *>("groupRanges");
  const auto *quality = dlg.findChild<QGroupBox *>("groupQuality");
  const auto *table = dlg.findChild<QTableWidget *>("tableBreakpoints");
  QVERIFY(chart);
  QVERIFY(segments);
  QVERIFY(ranges);
  QVERIFY(quality);
  QVERIFY(table);
  // Designer now uses three independent groups in the right column,
  // rather than the former "panelSettings" wrapper. Test geometry
  // structurally instead of depending on one screen's font metrics.
  QVERIFY(chart->width() >= 460);
  QVERIFY(segments->width() >= 200);
  QVERIFY(segments->geometry().left() > chart->geometry().right());
  QCOMPARE(ranges->geometry().left(), segments->geometry().left());
  QCOMPARE(quality->geometry().left(), segments->geometry().left());
  QVERIFY(segments->geometry().top() <= ranges->geometry().top());
  QVERIFY(ranges->geometry().top() <= quality->geometry().top());
  QCOMPARE(table->rowCount(), 1);
  QVERIFY(table->cellWidget(0, 1));
}

void SegmentConfigDlgTest::changesSegmentCountAndBreakpoints() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  const std::vector<double> y{5, 25, 55, 105, 155, 255};
  for (auto algo : {calibfit::FittingAlgo::MultiLine,
                    calibfit::FittingAlgo::Poly,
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


void SegmentConfigDlgTest::supportsTwelveSegmentsWithEnoughPoints() {
  std::vector<double> x, y;
  for (int i = 0; i < 16; ++i) {
    x.push_back(i * 10.0);
    y.push_back(i * 15.0 + 2.0);
  }
  for (const auto algo : {calibfit::FittingAlgo::MultiLine,
                          calibfit::FittingAlgo::Poly,
                          calibfit::FittingAlgo::SplineCubic}) {
    SegmentConfigDlg dlg(algo, x, y, {}, false, ThemeMode::VsLight);
    auto *count = dlg.findChild<QComboBox *>("comboSegmentCount");
    auto *knots = dlg.findChild<QTableWidget *>("tableBreakpoints");
    auto *ranges = dlg.findChild<QTableWidget *>("tableRanges");
    QVERIFY(count && knots && ranges);
    const int index = count->findText(QStringLiteral("12"));
    QVERIFY(index >= 0);
    QVERIFY(count->model()->index(index, 0).flags().testFlag(Qt::ItemIsEnabled));
    count->setCurrentIndex(index);
    QCOMPARE(count->currentText(), QStringLiteral("12"));
    QCOMPARE(knots->rowCount(), 11);
    QCOMPARE(ranges->rowCount(), 12);
    QCOMPARE(dlg.breakpoints().size(), size_t(11));
  }
}

void SegmentConfigDlgTest::polynomialDegreeAndGlobalMode() {
  const std::vector<double> x{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
  std::vector<double> y;
  for (double v:x) y.push_back(2+3*v+0.04*v*v);
  SegmentConfigDlg dlg(calibfit::FittingAlgo::Poly,x,y,{},false,ThemeMode::VsLight);
  auto *count=dlg.findChild<QComboBox *>("comboSegmentCount");
  auto *degree=dlg.findChild<QComboBox *>("comboDegree");
  auto *breaks=dlg.findChild<QTableWidget *>("tableBreakpoints");
  QVERIFY(count && degree && breaks);
  QCOMPARE(count->currentText(),QStringLiteral("1"));
  QCOMPARE(dlg.breakpoints().size(),size_t(0));
  QCOMPARE(degree->currentText(),QStringLiteral("2"));
  degree->setCurrentIndex(degree->findText(QStringLiteral("5")));
  QCOMPARE(dlg.degree(),unsigned(5));
  QVERIFY(!count->model()->index(count->findText(QStringLiteral("12")),0)
           .flags().testFlag(Qt::ItemIsEnabled));
  count->setCurrentIndex(count->findText(QStringLiteral("2")));
  QCOMPARE(dlg.breakpoints().size(),size_t(1));
}

void SegmentConfigDlgTest::restoresManualSplineBreakpoints() {
  const std::vector<double> x{0,10,20,30,40,50};
  const std::vector<double> y{1,11,21,31,41,51};
  SegmentConfigDlg dlg(calibfit::FittingAlgo::SplineCubic,x,y,{20.0,40.0},
                       true,ThemeMode::VsLight);
  auto *count=dlg.findChild<QComboBox *>("comboSegmentCount");
  auto *table=dlg.findChild<QTableWidget *>("tableBreakpoints");
  auto *ranges=dlg.findChild<QTableWidget *>("tableRanges");
  QVERIFY(count && table && ranges);
  QCOMPARE(count->currentText(),QStringLiteral("3"));
  QVERIFY(dlg.breakpoints()==(std::vector<double>{20.0,40.0}));
  QCOMPARE(table->rowCount(),2);
  QCOMPARE(ranges->rowCount(),3);
}

void SegmentConfigDlgTest::splineManualPreviewMatchesFittedModel() {
  const std::vector<double> x{0, 1, 2, 3, 4, 5};
  const std::vector<double> y{1, 6.4, 12.6, 19.6, 27.4, 36};
  SegmentConfigDlg dlg(calibfit::FittingAlgo::SplineCubic, x, y, {2.0},
                       true, ThemeMode::VsLight);
  QVERIFY(dlg.breakpoints()==(std::vector<double>{2.0}));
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

void SegmentConfigDlgTest::cubicSplineIsPiecewiseCubic() {
  const std::vector<double> x{0, 10, 20, 30, 40};
  const std::vector<double> y{1, 11, 21, 31, 41};
  SegmentConfigDlg dlg(calibfit::FittingAlgo::SplineCubic, x, y, {},
                       false, ThemeMode::VsLight);
  const auto *description = dlg.findChild<QLabel *>("lblDescription");
  QVERIFY(description);
  QVERIFY(description->text().contains(QStringLiteral("分段三次多项式")));
}

void SegmentConfigDlgTest::distinguishesFittingStates() {
  using calibfit::SegmentFitStatus;
  using calibfit::resolveSegmentFitStatus;
  QVERIFY(resolveSegmentFitStatus(false, false) == SegmentFitStatus::Unconfigured);
  QVERIFY(resolveSegmentFitStatus(true, false) == SegmentFitStatus::Configured);
  QVERIFY(resolveSegmentFitStatus(true, true) == SegmentFitStatus::Fitted);
}

QTEST_MAIN(SegmentConfigDlgTest)
#include "SegmentConfigDlgTest.moc"
