#include "CurveChartView.h"

#include <QAbstractAxis>
#include <QApplication>
#include <QContextMenuEvent>
#include <QChart>
#include <QChartView>
#include <QColor>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QLegend>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <vector>

#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/po/ItemPo.h"
#include "ui_CurveChartView.h"

QT_CHARTS_USE_NAMESPACE

namespace {

struct ChartPalette {
  QColor viewBg;
  QColor plotArea;
  QColor axisLabel;
  QColor axisLine;
  QColor grid;
  QColor minorGrid;
  QColor tooltipBg;
  QColor tooltipBorder;
  QColor tooltipText;
};

ChartPalette paletteForTheme(ThemeMode theme) {
  const QColor tooltipBorder = QColor(255, 80, 80, 180);
  if (theme == ThemeMode::VsDark) {
    return {QColor("#1e1e1e"),       QColor("#252526"), QColor("#d4d4d4"),
            QColor("#d4d4d4"),       QColor("#3f3f46"), QColor("#2f2f33"),
            QColor(37, 37, 38, 230), tooltipBorder,     QColor("#d4d4d4")};
  }
  return {QColor("#ffffff"),          QColor("#ffffff"), QColor("#1e1e1e"),
          QColor("#6b6b6b"),          QColor("#d0d0d0"), QColor("#e4e4e4"),
          QColor(255, 255, 255, 230), tooltipBorder,     QColor("#222222")};
}

} // namespace

CurveChartView::CurveChartView(QWidget *parent)
    : QWidget(parent), ui(new Ui::CurveChartView) {
  ui->setupUi(this);
  // Coalesce high-frequency mouse moves, without losing the last position.
  m_dragTimer = new QTimer(this);
  m_dragTimer->setSingleShot(true);
  m_dragTimer->setInterval(16);
  connect(m_dragTimer, &QTimer::timeout, this, &CurveChartView::updatePlot);

  const auto acceptInput = [this] {
    const double lo = ui->spinXMin->value();
    const double hi = ui->spinXMax->value();
    if (!std::isfinite(lo) || !std::isfinite(hi) || !(lo < hi)) {
      syncRangeControls();
      return;
    }
    if (lo == m_viewMin && hi == m_viewMax)
      return;
    m_viewMin = lo;
    m_viewMax = hi;
    m_customRange = true;
    setRangeMode(2);
    m_dragTimer->stop();
    syncRangeControls();
    updatePlot();
  };
  connect(ui->spinXMin, &QDoubleSpinBox::editingFinished, this, acceptInput);
  connect(ui->spinXMax, &QDoubleSpinBox::editingFinished, this, acceptInput);
  connect(ui->btnResetRange, &QPushButton::clicked, this, [this] {
    if (!m_rangeReady)
      return;
    setPreviewRangeMode(m_defaultRangeMode);
  });

  ui->rangeSlider->onChanged = [this] {
    if (!m_rangeReady || !(m_rangeMax > m_rangeMin))
      return;
    const auto value = [this](int p) {
      return m_rangeMin + (m_rangeMax - m_rangeMin) * p / 1000.0;
    };
    if (ui->rangeSlider->lastMovedLeft()) {
      const double x = value(ui->rangeSlider->leftValue());
      if (x >= m_viewMax) {
        syncRangeControls();
        return;
      }
      m_viewMin = x;
    } else {
      const double x = value(ui->rangeSlider->rightValue());
      if (x <= m_viewMin) {
        syncRangeControls();
        return;
      }
      m_viewMax = x;
    }
    m_customRange = true;
    setRangeMode(2);
    syncRangeControls();
    if (!m_dragTimer->isActive())
      m_dragTimer->start();
  };

  ui->chartView->setRenderHint(QPainter::Antialiasing);
  ui->chartView->setMouseTracking(true);
  ui->chartView->viewport()->setMouseTracking(true);
  ui->chartView->viewport()->installEventFilter(this);
  ui->chartView->setViewportUpdateMode(
      QGraphicsView::BoundingRectViewportUpdate);

  auto *chart = new QChart();
  chart->setMargins(QMargins(8, 4, 8, 4));
  chart->setAnimationOptions(QChart::NoAnimation);
  auto *axisX = new QValueAxis();
  auto *axisY = new QValueAxis();
  axisX->setTitleText(tr("浓度(X)"));
  axisY->setTitleText(tr("反应度(Y)"));
  axisX->setRange(0, 10);
  axisY->setRange(0, 10);
  axisX->setTickCount(9);
  axisY->setTickCount(9);
  chart->addAxis(axisX, Qt::AlignBottom);
  chart->addAxis(axisY, Qt::AlignLeft);

  // Create these series ONCE. Dragging only calls QXYSeries::replace().
  auto makeLine = [chart, axisX, axisY](const QString &name) {
    auto *line = new QLineSeries(chart);
    line->setName(name);
    chart->addSeries(line);
    line->attachAxis(axisX);
    line->attachAxis(axisY);
    return line;
  };
  m_linearSeries = makeLine(tr("线性范围"));
  m_extraLeftSeries = makeLine(tr("外推计算"));
  m_extraRightSeries = makeLine(tr("外推计算"));

  m_pointsSeries = new QScatterSeries(chart);
  m_pointsSeries->setName(tr("定标点"));
  m_pointsSeries->setMarkerShape(QScatterSeries::MarkerShapeCircle);
  m_pointsSeries->setMarkerSize(9.5);
  chart->addSeries(m_pointsSeries);
  m_pointsSeries->attachAxis(axisX);
  m_pointsSeries->attachAxis(axisY);

  m_hoverSeries = new QScatterSeries(chart);
  m_hoverSeries->setName(tr("选中点"));
  m_hoverSeries->setMarkerShape(QScatterSeries::MarkerShapeCircle);
  m_hoverSeries->setMarkerSize(15);
  chart->addSeries(m_hoverSeries);
  m_hoverSeries->attachAxis(axisX);
  m_hoverSeries->attachAxis(axisY);

  chart->legend()->hide();
  ui->chartView->setChart(chart);
  connect(chart, &QChart::plotAreaChanged, this,
          [this](const QRectF &) { positionGuideLabels(); });

  m_tipLabel = new QLabel(ui->chartView->viewport());
  m_tipLabel->setVisible(false);
  m_tipLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  m_tipLabel->setTextFormat(Qt::PlainText);
  m_tipLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  m_tipLabel->setMargin(9);
  auto *shadow = new QGraphicsDropShadowEffect(m_tipLabel);
  shadow->setBlurRadius(14);
  shadow->setOffset(0, 3);
  shadow->setColor(QColor(0, 0, 0, 60));
  m_tipLabel->setGraphicsEffect(shadow);

  m_noDataLabel =
      new QLabel(tr("当前区间无有效曲线"), ui->chartView->viewport());
  m_noDataLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  m_noDataLabel->setAlignment(Qt::AlignCenter);
  m_noDataLabel->adjustSize();
  m_noDataLabel->hide();

  applyChartPalette();
  updateTooltipStyle();
}

CurveChartView::~CurveChartView() { delete ui; }

void CurveChartView::applyTheme(ThemeMode theme) {
  if (theme == m_themeMode)
    return;
  m_themeMode = theme;
  applyChartPalette();
  updateTooltipStyle();
  positionGuideLabels();
}

void CurveChartView::applyChartPalette() {
  QChart *chart = ui->chartView->chart();
  if (!chart)
    return;
  const ChartPalette palette = paletteForTheme(m_themeMode);
  ui->chartView->setBackgroundBrush(palette.viewBg);
  chart->setBackgroundBrush(palette.viewBg);
  chart->setBackgroundRoundness(0);
  chart->setPlotAreaBackgroundBrush(palette.plotArea);
  chart->setPlotAreaBackgroundVisible(true);
  chart->setTitleBrush(palette.axisLabel);
  for (QAbstractAxis *axis : chart->axes()) {
    if (auto *value = qobject_cast<QValueAxis *>(axis)) {
      value->setLinePenColor(palette.axisLine);
      value->setLabelsColor(palette.axisLabel);
      value->setGridLineColor(palette.grid);
      value->setMinorGridLineColor(palette.minorGrid);
      value->setTitleBrush(palette.axisLabel);
    }
  }

  const bool dark = m_themeMode == ThemeMode::VsDark;
  const QColor solidColor = dark ? QColor("#78acff") : QColor("#236ab9");
  const QColor outsideColor = dark ? QColor("#e9a04c") : QColor("#b86c21");
  const QColor pointColor = dark ? QColor("#51c98c") : QColor("#1b9a64");
  for (QLineSeries *line : {m_linearSeries.data(), m_extraLeftSeries.data(),
                            m_extraRightSeries.data()}) {
    QPen pen(line == m_linearSeries ? solidColor : outsideColor, 2.5);
    pen.setStyle(line == m_linearSeries ? Qt::SolidLine : Qt::DashLine);
    pen.setCapStyle(Qt::RoundCap);
    line->setPen(pen);
  }
  m_pointsSeries->setColor(pointColor);
  m_pointsSeries->setBorderColor(dark ? QColor("#b0f5d2") : QColor("#0e724a"));
  m_hoverSeries->setColor(dark ? QColor("#254a40") : QColor("#e2f8ee"));
  m_hoverSeries->setBorderColor(pointColor);
  const QLineSeries *bases[] = {m_linearSeries, m_extraLeftSeries,
                                m_extraRightSeries};
  for (int k = 0; k < 3; ++k)
    for (const auto &fragment : m_curveFragments[k])
      if (fragment)
        fragment->setPen(bases[k]->pen());
}

void CurveChartView::updateTooltipStyle() {
  if (!m_tipLabel)
    return;
  const bool dark = m_themeMode == ThemeMode::VsDark;
  m_tipLabel->setStyleSheet(
      dark ? QStringLiteral("QLabel { background: #303137; color: #f1f4f6;"
                            " border: 1px solid #52545a; border-radius: 5px;"
                            " font-size: 12px; }")
           : QStringLiteral("QLabel { background: #ffffff; color: #20252b;"
                            " border: 1px solid #d2d7dd; border-radius: 5px;"
                            " font-size: 12px; }"));
  m_noDataLabel->setStyleSheet(
      dark ? QStringLiteral("color: #b9bbc0; background: transparent;")
           : QStringLiteral("color: #6b7280; background: transparent;"));
}

void CurveChartView::hideHover() {
  if (!m_hasHover)
    return;
  m_hasHover = false;
  m_hoverSeries->clear();
  m_tipLabel->hide();
}

bool CurveChartView::eventFilter(QObject *obj, QEvent *ev) {
  if (obj != ui->chartView->viewport())
    return QWidget::eventFilter(obj, ev);
  auto *viewport = ui->chartView->viewport();
  auto *chart = ui->chartView->chart();
  if (ev->type() == QEvent::ContextMenu && m_guidesEditable && m_rangeReady) {
    auto *menu = static_cast<QContextMenuEvent *>(ev);
    const int label = guideLabelAt(menu->pos());
    const int index = label >= 0 ? label : guideAt(menu->pos());
    const auto pos = viewToChart(menu->pos());
    if (index >= 0 || chart->plotArea().contains(pos)) {
      emit segmentGuideMenuRequested(index,
          chart->mapToValue(pos, m_pointsSeries).x(), menu->globalPos());
      return true;
    }
  } else if (ev->type() == QEvent::MouseButtonPress) {
    auto *mouse = static_cast<QMouseEvent *>(ev);
    if (mouse->button() == Qt::LeftButton) {
      const int label = guideLabelAt(mouse->pos());
      m_activeGuide = label >= 0 ? label : guideAt(mouse->pos());
      if (m_activeGuide >= 0) {
        m_guidePress = mouse->pos();
        m_guideGrabOffset = chart->mapToValue(viewToChart(mouse->pos()),
                                              m_pointsSeries).x() -
                            m_segmentGuides[m_activeGuide];
        m_guideDragged = false;
        hideHover();
        setHoveredGuide(m_activeGuide);
        return true;
      }
    }
  } else if (ev->type() == QEvent::MouseButtonRelease && m_activeGuide >= 0) {
    auto *mouse = static_cast<QMouseEvent *>(ev);
    if (mouse->button() == Qt::LeftButton) {
      m_activeGuide = -1;
      if (m_guideDragged) emit segmentDragFinished();
      m_guideDragged = false;
      setHoveredGuide(guideUnderMouse(mouse->pos()));
      return true;
    }
  } else if (ev->type() == QEvent::UngrabMouse && m_activeGuide >= 0) {
    m_activeGuide = -1;
    if (m_guideDragged) emit segmentDragFinished();
    m_guideDragged = false;
    setHoveredGuide(-1);
  } else if (ev->type() == QEvent::Leave) {
    if (m_activeGuide < 0) setHoveredGuide(-1);
    hideHover();
  } else if (ev->type() == QEvent::Resize) {
    hideHover();
    positionGuideLabels();
    m_noDataLabel->move((viewport->width() - m_noDataLabel->width()) / 2,
                         (viewport->height() - m_noDataLabel->height()) / 2);
  } else if (ev->type() == QEvent::MouseMove) {
    auto *mouse = static_cast<QMouseEvent *>(ev);
    if (m_activeGuide >= 0 && m_guidesEditable) {
      if (!m_guideDragged &&
          (mouse->pos() - m_guidePress).manhattanLength() >= QApplication::startDragDistance()) {
        m_guideDragged = true;
        emit segmentDragStarted();
      }
      if (m_guideDragged)
        emit segmentGuideMoved(m_activeGuide,
            chart->mapToValue(viewToChart(mouse->pos()), m_pointsSeries).x() -
                m_guideGrabOffset);
      if (m_activeGuide >= 0) setHoveredGuide(m_activeGuide);
      return true;
    }
    const int hovered = guideUnderMouse(mouse->pos());
    setHoveredGuide(hovered);
    if (hovered >= 0) {
      hideHover();
      return true;
    }
    if (!m_pointsData.isEmpty()) {
      QPointF picked;
      if (pickNearestPoint(mouse->pos(), picked) <= m_pickRadiusPx) {
        if (!m_hasHover || m_hoveredPoint != picked) {
          m_hoveredPoint = picked;
          m_hasHover = true;
          m_hoverSeries->replace(QVector<QPointF>{picked});
          showTipAt(picked);
        }
      } else {
        hideHover();
      }
    }
  }
  return QWidget::eventFilter(obj, ev);
}

void CurveChartView::setRangeMode(int mode) {
  if (m_previewRangeMode == mode) return;
  m_previewRangeMode = mode;
  emit previewRangeModeChanged(mode);
}

void CurveChartView::setPreviewRangeMode(int mode) {
  if (mode == 2) {
    m_customRange = true;
    setRangeMode(mode);
    return;
  }
  if (mode != 0 && mode != 1) return;
  m_defaultRangeMode = mode;
  setRangeMode(mode);
  m_customRange = false;
  if (!m_rangeReady) return;
  const bool linear = mode == 1 && m_rangeMax > m_rangeMin;
  m_viewMin = linear ? m_rangeMin : m_sampleMin;
  m_viewMax = linear ? m_rangeMax : m_sampleMax;
  if (!(m_viewMax > m_viewMin)) {
    m_viewMin -= 0.5;
    m_viewMax += 0.5;
  }
  m_dragTimer->stop();
  syncRangeControls();
  updatePlot();
}

void CurveChartView::syncRangeControls() {
  const QSignalBlocker blockMin(ui->spinXMin);
  const QSignalBlocker blockMax(ui->spinXMax);
  ui->spinXMin->setValue(m_viewMin);
  ui->spinXMax->setValue(m_viewMax);
  if (m_rangeMax > m_rangeMin) {
    const auto position = [this](double x) {
      const double t = (x - m_rangeMin) / (m_rangeMax - m_rangeMin);
      return qRound(1000.0 * qBound(0.0, t, 1.0));
    };
    ui->rangeSlider->setValues(position(m_viewMin), position(m_viewMax));
  }
}

void CurveChartView::setCurve(const FittingPo &curve) {
  m_dragTimer->stop();
  std::shared_ptr<calibfit::PcModelAdapter> model;
  if (curve.coefficients) {
    model = std::make_shared<calibfit::PcModelAdapter>();
    if (!model->create(calibfit::FittingAlgo(curve.method), *curve.coefficients))
      model.reset();
  }
  if (model) model->setDomain(curve.lineMin, curve.lineMax);
  std::vector<double> xs, ys;
  for (const auto &point : curve.points) {
    xs.push_back(point.concentration);
    ys.push_back(point.response);
  }
  if (model) model->setPoint(xs, ys);
  if (xs.empty() || xs.size() != ys.size()) {
    clearAll();
    return;
  }

  QVector<QPointF> points;
  points.reserve(static_cast<int>(xs.size()));
  for (std::size_t i = 0; i < xs.size(); ++i)
    if (std::isfinite(xs[i]) && std::isfinite(ys[i]))
      points.append(QPointF(xs[i], ys[i]));
  if (points.isEmpty()) {
    clearAll();
    return;
  }

  const auto minX = std::min_element(
      points.cbegin(), points.cend(),
      [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });
  const auto maxX = std::max_element(
      points.cbegin(), points.cend(),
      [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });
  const auto minY = std::min_element(
      points.cbegin(), points.cend(),
      [](const QPointF &a, const QPointF &b) { return a.y() < b.y(); });
  const auto maxY = std::max_element(
      points.cbegin(), points.cend(),
      [](const QPointF &a, const QPointF &b) { return a.y() < b.y(); });

  const double newXMin = minX->x(), newXMax = maxX->x();
  const bool linearValid = std::isfinite(curve.lineMin) &&
                           std::isfinite(curve.lineMax) &&
                           curve.lineMax > curve.lineMin;
  const bool reset =
      curve.id != m_lastCurveId || !m_rangeReady || m_pointsData != points;
  m_lastCurveId = curve.id;
  m_model = std::move(model);
  // Default to the configured linear range instead of the calibrator extrema.
  // Keep a manually adjusted preview only while the same point set is active.
  // When the linear range changes, an automatic preview follows the new range.
  if (reset || !m_customRange) {
    if (m_previewRangeMode == 2) setRangeMode(m_defaultRangeMode);
    const bool linear = m_previewRangeMode == 1 && linearValid;
    m_viewMin = linear ? curve.lineMin : newXMin;
    m_viewMax = linear ? curve.lineMax : newXMax;
    if (!(m_viewMax > m_viewMin)) {
      m_viewMin -= 0.5;
      m_viewMax += 0.5;
    }
    m_customRange = false;
  }
  m_sampleMin = newXMin;
  m_sampleMax = newXMax;
  m_sampleYMin = minY->y();
  m_sampleYMax = maxY->y();
  m_pointsData = std::move(points);
  m_pointsSeries->replace(m_pointsData);
  m_rangeMin = curve.lineMin;
  m_rangeMax = curve.lineMax;
  m_rangeReady = true;
  ui->rangeSlider->setEnabled(linearValid);
  ui->spinXMin->setEnabled(true);
  ui->spinXMax->setEnabled(true);
  ui->btnResetRange->setEnabled(true);
  syncRangeControls();
  hideHover();
  updatePlot();
}

void CurveChartView::updatePlot() {
  if (!m_rangeReady)
    return;
  const double viewMin = m_viewMin;
  const double viewMax = m_viewMax;
  if (!(viewMax > viewMin))
    return;
  const bool linearValid = std::isfinite(m_rangeMin) &&
                           std::isfinite(m_rangeMax) && m_rangeMax > m_rangeMin;
  const int samples = (m_customRange || m_previewRangeMode == 0) ? 240 : 50;
  double plotYMin = std::numeric_limits<double>::infinity();
  double plotYMax = -std::numeric_limits<double>::infinity();

  // Preserve discontinuities: a non-finite sample ends the current
  // polyline instead of joining two otherwise unrelated valid points.
  auto *chart = ui->chartView->chart();
  const auto updatePart = [&](QLineSeries *series, int group, double lo,
                              double hi) {
    QVector<QVector<QPointF>> runs;
    QVector<QPointF> run;
    if (m_model && hi > lo) {
      const int count = qBound(2,
                               static_cast<int>(std::ceil(samples * (hi - lo) /
                                                          (viewMax - viewMin))),
                               samples);
      run.reserve(count + 1);
      for (int i = 0; i <= count; ++i) {
        const double x = lo + (hi - lo) * i / count;
        const double y = m_model->forward(x);
        if (!std::isfinite(y)) {
          if (!run.isEmpty())
            runs.append(run);
          run.clear();
          continue;
        }
        run.append(QPointF(x, y));
        plotYMin = std::min(plotYMin, y);
        plotYMax = std::max(plotYMax, y);
      }
    }
    if (!run.isEmpty())
      runs.append(run);
    if (runs.isEmpty())
      series->clear();
    else
      series->replace(runs.first());

    auto &fragments = m_curveFragments[group];
    for (int i = 1; i < runs.size(); ++i) {
      if (fragments.size() < i) {
        auto *fragment = new QLineSeries(chart);
        chart->addSeries(fragment);
        fragment->attachAxis(chart->axes(Qt::Horizontal).first());
        fragment->attachAxis(chart->axes(Qt::Vertical).first());
        fragment->setPen(series->pen());
        fragments.append(fragment);
      }
      fragments[i - 1]->replace(runs[i]);
    }
    for (int i = std::max(0, runs.size() - 1); i < fragments.size(); ++i)
      fragments[i]->clear();
  };
  const QString label =
      linearValid ? tr("线性范围") : tr("拟合曲线（线性范围无效）");
  if (m_linearSeries->name() != label)
    m_linearSeries->setName(label);
  if (linearValid) {
    updatePart(m_linearSeries, 0, std::max(viewMin, m_rangeMin),
               std::min(viewMax, m_rangeMax));
    updatePart(m_extraLeftSeries, 1, viewMin, std::min(viewMax, m_rangeMin));
    updatePart(m_extraRightSeries, 2, std::max(viewMin, m_rangeMax), viewMax);
  } else {
    updatePart(m_linearSeries, 0, viewMin, viewMax);
    m_extraLeftSeries->clear();
    m_extraRightSeries->clear();
    for (int k : {1, 2})
      for (const auto &fragment : m_curveFragments[k])
        if (fragment)
          fragment->clear();
  }

  const double width = viewMax - viewMin;
  auto *axisX = qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first());
  auto *axisY = qobject_cast<QValueAxis *>(chart->axes(Qt::Vertical).first());
  axisX->setRange(viewMin - width * 0.04, viewMax + width * 0.04);

  // Use the visible fitted curve, not the full calibrator Y extent:
  // the configured linear range may extend beyond the calibration points.
  for (const QPointF &p : m_pointsData) {
    if (p.x() >= viewMin && p.x() <= viewMax) {
      plotYMin = std::min(plotYMin, p.y());
      plotYMax = std::max(plotYMax, p.y());
    }
  }
  if (std::isfinite(plotYMin) && std::isfinite(plotYMax)) {
    const double margin = std::max(1e-6, (plotYMax - plotYMin) * 0.10);
    axisY->setRange(plotYMin - margin, plotYMax + margin);
  } else {
    // Do not leave the previous preview's Y scale behind.
    const double span = std::max(1.0, m_sampleYMax - m_sampleYMin);
    axisY->setRange(m_sampleYMin - 0.1 * span, m_sampleYMax + 0.1 * span);
  }
  const bool emptyRange =
      m_customRange && !std::isfinite(plotYMin) && !std::isfinite(plotYMax);
  m_noDataLabel->setVisible(emptyRange);
  if (emptyRange)
    m_noDataLabel->move(
        (ui->chartView->viewport()->width() - m_noDataLabel->width()) / 2,
        (ui->chartView->viewport()->height() - m_noDataLabel->height()) / 2);
  updateGuides();
  // The hover marker is independent of curve redraw and stays green.
  hideHover();
}

void CurveChartView::clearAll() {
  m_dragTimer->stop();
  m_lastCurveId = 0;
  m_model.reset();
  m_rangeReady = false;
  m_customRange = false;
  m_pointsData.clear();
  setSegmentGuides({}, false);
  m_linearSeries->clear();
  m_extraLeftSeries->clear();
  m_extraRightSeries->clear();
  m_pointsSeries->clear();
  for (auto &group : m_curveFragments)
    for (const auto &fragment : group)
      if (fragment)
        fragment->clear();
  m_noDataLabel->hide();
  hideHover();
  ui->rangeSlider->setEnabled(false);
  ui->spinXMin->setEnabled(false);
  ui->spinXMax->setEnabled(false);
  ui->btnResetRange->setEnabled(false);
}

void CurveChartView::setSegmentGuides(const QVector<double> &knots, bool editable) {
  m_segmentGuides = knots;
  m_guidesEditable = editable;
  if (!editable || m_activeGuide >= knots.size()) {
    if (m_guideDragged) emit segmentDragFinished();
    m_guideDragged = false;
    m_activeGuide = -1;
    setHoveredGuide(-1);
  }
  if (m_hoveredGuide >= knots.size()) setHoveredGuide(-1);
  updateGuides();
}

void CurveChartView::updateGuides() {
  auto *chart = ui->chartView->chart();
  auto *axisX = qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first());
  auto *axisY = qobject_cast<QValueAxis *>(chart->axes(Qt::Vertical).first());
  while (m_guideSeries.size() < m_segmentGuides.size()) {
    auto *line = new QLineSeries(chart);
    chart->addSeries(line);
    line->attachAxis(axisX);
    line->attachAxis(axisY);
    line->setObjectName(QStringLiteral("segmentGuideLine%1").arg(m_guideSeries.size() + 1));
    m_guideSeries.append(line);
  }
  for (int i = 0; i < m_guideSeries.size(); ++i) {
    auto *line = m_guideSeries[i].data();
    if (i >= m_segmentGuides.size() || m_segmentGuides[i] < axisX->min() ||
        m_segmentGuides[i] > axisX->max()) {
      line->clear();
      continue;
    }
    const double x = m_segmentGuides[i];
    line->replace(QVector<QPointF>{{x, axisY->min()}, {x, axisY->max()}});
  }
  updateGuideAppearance();
  positionGuideLabels();
}

int CurveChartView::guideUnderMouse(const QPoint &position) const {
  const int label = guideLabelAt(position);
  return label >= 0 ? label : guideAt(position);
}

void CurveChartView::setHoveredGuide(int index) {
  const bool valid = m_guidesEditable && index >= 0 && index < m_segmentGuides.size();
  const int next = valid ? index : -1;
  const bool changed = m_hoveredGuide != next;
  m_hoveredGuide = next;
  auto *viewport = ui->chartView->viewport();
  if (valid) {
    viewport->setCursor(Qt::SizeHorCursor);
    viewport->setToolTip(tr("拖动调整分段点 %1（浓度：%2）")
        .arg(index + 1).arg(m_segmentGuides[index], 0, 'g', 8));
  } else {
    viewport->unsetCursor();
    viewport->setToolTip(QString());
  }
  if (changed) updateGuideAppearance();
}

void CurveChartView::updateGuideAppearance() {
  const int highlighted = m_activeGuide >= 0 ? m_activeGuide : m_hoveredGuide;
  const bool dark = m_themeMode == ThemeMode::VsDark;
  for (int i = 0; i < m_guideSeries.size(); ++i) {
    const bool active = m_guidesEditable && i == highlighted;
    const QPen pen(active ? QColor(dark ? "#f3b342" : "#b87513")
                          : QColor("#d19537"),
                   active ? 2.7 : 1.5, Qt::DashLine);
    if (m_guideSeries[i]->pen() != pen) m_guideSeries[i]->setPen(pen);
  }
  for (int i = 0; i < m_guideLabels.size(); ++i) {
    const bool active = m_guidesEditable && i == highlighted;
    const QString style = dark
        ? (active
            ? QStringLiteral("QLabel { background:#d19537; color:#202020; border:1px solid #f3b342; border-radius:3px; padding:2px 5px; }")
            : QStringLiteral("QLabel { background:#483922; color:#f5ce85; border:1px solid #d19537; border-radius:3px; padding:2px 5px; }"))
        : (active
            ? QStringLiteral("QLabel { background:#d19537; color:#202020; border:1px solid #b87513; border-radius:3px; padding:2px 5px; }")
            : QStringLiteral("QLabel { background:#fff5df; color:#805516; border:1px solid #d19537; border-radius:3px; padding:2px 5px; }"));
    auto *label = m_guideLabels[i];
    if (label->styleSheet() != style) label->setStyleSheet(style);
  }
}

void CurveChartView::positionGuideLabels() {
  if (!ui->chartView->chart()) return;
  auto *viewport = ui->chartView->viewport();
  auto *chart = ui->chartView->chart();
  while (m_guideLabels.size() < m_segmentGuides.size()) {
    auto *label = new QLabel(viewport);
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    label->setAlignment(Qt::AlignCenter);
    label->setObjectName(QStringLiteral("segmentGuideLabel%1").arg(m_guideLabels.size() + 1));
    m_guideLabels.append(label);
  }
  updateGuideAppearance();
  const QRectF plot = chart->plotArea();
  const auto topLeft = ui->chartView->mapFromScene(chart->mapToScene(plot.topLeft()));
  const auto bottomRight = ui->chartView->mapFromScene(chart->mapToScene(plot.bottomRight()));
  const QRect bounds = QRect(topLeft, bottomRight).intersected(viewport->rect());
  int rightEdges[3] = {bounds.left() - 4, bounds.left() - 4, bounds.left() - 4};
  for (int i = 0; i < m_guideLabels.size(); ++i) {
    auto *label = m_guideLabels[i];
    label->hide();
    if (!m_rangeReady || !m_guidesEditable || i >= m_segmentGuides.size() ||
        bounds.width() < 40 || m_segmentGuides[i] < m_viewMin ||
        m_segmentGuides[i] > m_viewMax) continue;
    label->setText(QStringLiteral("X = %1").arg(m_segmentGuides[i], 0, 'g', 8));
    label->adjustSize();
    if (label->width() > bounds.width()) continue;
    const int x = qRound(dataToView(QPointF(m_segmentGuides[i], 0)).x());
    const int left = qBound(bounds.left(), x - label->width() / 2,
                            bounds.right() - label->width() + 1);
    for (int row = 0; row < 3; ++row) {
      const int top = bounds.top() + 3 + row * (label->height() + 3);
      if (left <= rightEdges[row] + 3 || top + label->height() > bounds.bottom()) continue;
      label->move(left, top);
      label->show();
      label->raise();
      rightEdges[row] = left + label->width();
      break;
    }
  }
}

int CurveChartView::guideLabelAt(const QPoint &position) const {
  if (!m_guidesEditable) return -1;
  for (int i = 0; i < m_guideLabels.size() && i < m_segmentGuides.size(); ++i)
    if (!m_guideLabels[i]->isHidden() && m_guideLabels[i]->geometry().contains(position))
      return i;
  return -1;
}

int CurveChartView::guideAt(const QPoint &position) const {
  if (!m_guidesEditable || !m_rangeReady) return -1;
  auto *chart = ui->chartView->chart();
  const auto pos = viewToChart(position);
  if (!chart->plotArea().contains(pos)) return -1;
  int result = -1;
  double nearest = 10.0;
  for (int i = 0; i < m_segmentGuides.size(); ++i) {
    const double px = chart->mapToPosition(QPointF(m_segmentGuides[i], 0),
                                          m_pointsSeries).x();
    const double distance = std::abs(px - pos.x());
    if (distance < nearest) { nearest = distance; result = i; }
  }
  return result;
}

// ─────────────────────────────── 坐标转换 helpers
// ───────────────────────────────
QPointF CurveChartView::dataToView(const QPointF &data) const {
  QChart *chart = ui->chartView->chart();
  if (!chart)
    return {};
  // QGraphicsView::mapFromScene() returns viewport coordinates.
  return ui->chartView->mapFromScene(
      chart->mapToScene(chart->mapToPosition(data)));
}

QPointF CurveChartView::viewToChart(const QPoint &viewPos) const {
  QChart *chart = ui->chartView->chart();
  if (!chart)
    return {};
  // Mouse positions from viewport events are already viewport coordinates.
  return chart->mapFromScene(ui->chartView->mapToScene(viewPos));
}

// ─────────────────────────────── 拾取与提示 ───────────────────────────────
int CurveChartView::pickNearestPoint(const QPoint &viewPos,
                                     QPointF &pickedDataPt) {
  QChart *chart = ui->chartView->chart();
  if (!chart || m_pointsData.isEmpty())
    return std::numeric_limits<int>::max();

  // 仅当鼠标位于 plotArea 内部（以 chart 坐标判断）
  const QPointF chartPos = viewToChart(viewPos);
  if (!chart->plotArea().contains(chartPos))
    return std::numeric_limits<int>::max();

  int bestDist = std::numeric_limits<int>::max();
  QPointF bestPt;

  // Compare directly in chart (pixel) coordinates without rounding or
  // converting each point through view/scene coordinates twice.
  double nearest = std::numeric_limits<double>::infinity();
  for (const QPointF &p : m_pointsData) {
    const QPointF pos = chart->mapToPosition(p);
    if (!chart->plotArea().contains(pos))
      continue;
    const double distance =
        std::hypot(pos.x() - chartPos.x(), pos.y() - chartPos.y());
    if (distance < nearest) {
      nearest = distance;
      bestPt = p;
    }
  }

  if (nearest <= m_pickRadiusPx) {
    pickedDataPt = bestPt;
    bestDist = static_cast<int>(nearest);
  }
  return bestDist;
}

void CurveChartView::showTipAt(const QPointF &dataPt) {
  if (!m_tipLabel)
    return;
  const QPoint anchor = dataToView(dataPt).toPoint();
  const QRect bounds = ui->chartView->viewport()->rect();
  if (!bounds.contains(anchor)) {
    hideHover();
    return;
  }
  m_tipLabel->setText(tr("浓度 X    %1\n反应度 Y  %2")
                          .arg(dataPt.x(), 0, 'g', 9)
                          .arg(dataPt.y(), 0, 'g', 9));
  m_tipLabel->adjustSize();
  // Prefer right/above; flip at the edges like a normal chart tooltip.
  QPoint pos(anchor.x() + 14, anchor.y() - m_tipLabel->height() - 12);
  if (pos.x() + m_tipLabel->width() > bounds.right() - 6)
    pos.setX(anchor.x() - m_tipLabel->width() - 14);
  if (pos.y() < bounds.top() + 6)
    pos.setY(anchor.y() + 14);
  pos.setX(qBound(
      bounds.left() + 4, pos.x(),
      std::max(bounds.left() + 4, bounds.right() - m_tipLabel->width() - 4)));
  pos.setY(qBound(
      bounds.top() + 4, pos.y(),
      std::max(bounds.top() + 4, bounds.bottom() - m_tipLabel->height() - 4)));
  m_tipLabel->move(pos);
  m_tipLabel->show();
}
