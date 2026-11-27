#include <QtTest>
#include <QApplication>

#include <QChart>
#include <QChartView>
#include <QLineSeries>
#include <QMouseEvent>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QValueAxis>

#include "database/calibfit/iface/FittingEnumDef.hpp"
#include "widgets/chart/CurveChartView.h"
#include "widgets/widget/XRangeSlider.h"

class CurveChartViewTest : public QObject {
  Q_OBJECT

private slots:
  void defaultsToLinearRangeAndResetsToIt();
  void keepsCustomPreviewWhenLinearRangeChanges();
  void fallsBackToSamplesWhenLinearRangeInvalid();
  void segmentGuidesPreserveLinearAndCustomPreview();
  void guideHoverHighlightsLineAndLabelWithoutClickMenu();
};

namespace {
FittingPo linearCurve() {
  FittingPo curve;
  curve.id = 42;
  curve.method = qint64(calibfit::FittingAlgo::Linear);
  curve.lineMin = 10.0;
  curve.lineMax = 80.0;
  calibfit::Coefficients coefficients{};
  coefficients.scalar_count = 2;
  coefficients.scalars[0] = 1.0f;
  coefficients.scalars[1] = 0.0f;
  curve.coefficients = coefficients;
  curve.points.append(FittPointPo(20.0, 20.0));
  curve.points.append(FittPointPo(40.0, 40.0));
  curve.points.append(FittPointPo(60.0, 60.0));
  return curve;
}
} // namespace

void CurveChartViewTest::defaultsToLinearRangeAndResetsToIt() {
  CurveChartView view;
  auto *minimum = view.findChild<QDoubleSpinBox *>("spinXMin");
  auto *maximum = view.findChild<QDoubleSpinBox *>("spinXMax");
  auto *slider = view.findChild<XRangeSlider *>("rangeSlider");
  auto *reset = view.findChild<QPushButton *>("btnResetRange");
  auto *chartView = view.findChild<QChartView *>("chartView");
  QVERIFY(minimum && maximum && slider && reset && chartView);

  auto curve = linearCurve();
  view.setCurve(curve);
  QCOMPARE(minimum->value(), 10.0);
  QCOMPARE(maximum->value(), 80.0);
  QCOMPARE(slider->leftValue(), 0);
  QCOMPARE(slider->rightValue(), 1000);
  QVERIFY(slider->isEnabled());
  QVERIFY(chartView->chart());
  const auto verticalAxes = chartView->chart()->axes(Qt::Vertical);
  QVERIFY(!verticalAxes.isEmpty());
  auto *yAxis = qobject_cast<QValueAxis *>(verticalAxes.first());
  QVERIFY(yAxis);
  QVERIFY(yAxis->min() < 10.0 && yAxis->max() > 80.0);

  // On an unchanged curve, an unmodified preview follows the linear range.
  curve.lineMin = 15.0;
  curve.lineMax = 90.0;
  view.setCurve(curve);
  QCOMPARE(minimum->value(), 15.0);
  QCOMPARE(maximum->value(), 90.0);
  QCOMPARE(slider->leftValue(), 0);
  QCOMPARE(slider->rightValue(), 1000);

  minimum->setValue(25.0);
  maximum->setValue(65.0);
  QVERIFY(QMetaObject::invokeMethod(maximum, "editingFinished",
                                    Qt::DirectConnection));
  QCOMPARE(minimum->value(), 25.0);
  QCOMPARE(maximum->value(), 65.0);
  reset->click();
  QCOMPARE(minimum->value(), 15.0);
  QCOMPARE(maximum->value(), 90.0);
  QCOMPARE(slider->leftValue(), 0);
  QCOMPARE(slider->rightValue(), 1000);
}

void CurveChartViewTest::keepsCustomPreviewWhenLinearRangeChanges() {
  CurveChartView view;
  auto *minimum = view.findChild<QDoubleSpinBox *>("spinXMin");
  auto *maximum = view.findChild<QDoubleSpinBox *>("spinXMax");
  auto *reset = view.findChild<QPushButton *>("btnResetRange");
  QVERIFY(minimum && maximum && reset);

  auto curve = linearCurve();
  view.setCurve(curve);
  minimum->setValue(25.0);
  maximum->setValue(65.0);
  QVERIFY(QMetaObject::invokeMethod(maximum, "editingFinished",
                                    Qt::DirectConnection));

  curve.lineMin = 15.0;
  curve.lineMax = 90.0;
  view.setCurve(curve);
  QCOMPARE(minimum->value(), 25.0);
  QCOMPARE(maximum->value(), 65.0);
  reset->click();
  QCOMPARE(minimum->value(), 15.0);
  QCOMPARE(maximum->value(), 90.0);

  // A new calibration curve always starts with its own linear range.
  curve.id = 43;
  curve.lineMin = 5.0;
  curve.lineMax = 70.0;
  view.setCurve(curve);
  QCOMPARE(minimum->value(), 5.0);
  QCOMPARE(maximum->value(), 70.0);
}

void CurveChartViewTest::fallsBackToSamplesWhenLinearRangeInvalid() {
  CurveChartView view;
  auto *minimum = view.findChild<QDoubleSpinBox *>("spinXMin");
  auto *maximum = view.findChild<QDoubleSpinBox *>("spinXMax");
  auto *slider = view.findChild<XRangeSlider *>("rangeSlider");
  QVERIFY(minimum && maximum && slider);
  auto curve = linearCurve();
  curve.lineMin = 10.0;
  curve.lineMax = 10.0;
  view.setCurve(curve);
  QCOMPARE(minimum->value(), 20.0);
  QCOMPARE(maximum->value(), 60.0);
  QVERIFY(!slider->isEnabled());
}

void CurveChartViewTest::segmentGuidesPreserveLinearAndCustomPreview() {
  CurveChartView view;
  auto *minimum = view.findChild<QDoubleSpinBox *>("spinXMin");
  auto *maximum = view.findChild<QDoubleSpinBox *>("spinXMax");
  auto *slider = view.findChild<XRangeSlider *>("rangeSlider");
  auto *reset = view.findChild<QPushButton *>("btnResetRange");
  QVERIFY(minimum && maximum && slider && reset);
  auto curve = linearCurve();
  view.setCurve(curve);
  view.setSegmentGuides({40.0}, true);
  QCOMPARE(minimum->value(), 10.0);
  QCOMPARE(maximum->value(), 80.0);
  QCOMPARE(slider->leftValue(), 0);
  QCOMPARE(slider->rightValue(), 1000);
  QVERIFY(view.findChild<QLabel *>("segmentGuideLabel1"));
  minimum->setValue(25.0);
  maximum->setValue(65.0);
  QVERIFY(QMetaObject::invokeMethod(maximum, "editingFinished", Qt::DirectConnection));
  curve.lineMax = 90.0;
  view.setCurve(curve);
  view.setSegmentGuides({50.0}, true);
  QCOMPARE(minimum->value(), 25.0);
  QCOMPARE(maximum->value(), 65.0);
  reset->click();
  QCOMPARE(minimum->value(), 10.0);
  QCOMPARE(maximum->value(), 90.0);
  QCOMPARE(slider->leftValue(), 0);
  QCOMPARE(slider->rightValue(), 1000);
}

void CurveChartViewTest::guideHoverHighlightsLineAndLabelWithoutClickMenu() {
  CurveChartView view;
  view.resize(700, 400);
  view.setCurve(linearCurve());
  view.setSegmentGuides({40.0}, true);
  view.show();
  auto *label = view.findChild<QLabel *>("segmentGuideLabel1");
  auto *chart = view.findChild<QChartView *>("chartView");
  QVERIFY(label && chart);
  QTRY_VERIFY(label->isVisible());
  QLineSeries *line = nullptr;
  for (auto *series : chart->chart()->series())
    if (series->objectName() == QStringLiteral("segmentGuideLine1"))
      line = qobject_cast<QLineSeries *>(series);
  QVERIFY(line);
  auto *viewport = chart->viewport();
  const auto move = [viewport](QPoint position) {
    QMouseEvent event(QEvent::MouseMove, QPointF(position), Qt::NoButton,
                      Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &event);
  };
  move(QPoint(0, 0));
  const auto normal = label->styleSheet();
  QCOMPARE(line->pen().widthF(), 1.5);
  move(label->geometry().center());
  QCOMPARE(line->pen().widthF(), 2.7);
  QVERIFY(label->styleSheet() != normal);
  QVERIFY(!viewport->toolTip().isEmpty());
  QSignalSpy request(&view, &CurveChartView::segmentGuideMenuRequested);
  QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier,
                    label->geometry().center());
  QCOMPARE(request.count(), 0);
  move(QPoint(0, 0));
  QCOMPARE(line->pen().widthF(), 1.5);
  QCOMPARE(label->styleSheet(), normal);
  const QPointF chartPoint = chart->chart()->mapToPosition(QPointF(40, 40), line);
  move(chart->mapFromScene(chart->chart()->mapToScene(chartPoint)));
  QCOMPARE(line->pen().widthF(), 2.7);
  QVERIFY(label->styleSheet() != normal);
  QEvent leave(QEvent::Leave);
  QApplication::sendEvent(viewport, &leave);
  QCOMPARE(line->pen().widthF(), 1.5);
  QCOMPARE(label->styleSheet(), normal);
}

QTEST_MAIN(CurveChartViewTest)
#include "CurveChartViewTest.moc"
