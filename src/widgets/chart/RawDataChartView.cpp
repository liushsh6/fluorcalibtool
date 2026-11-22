#include "RawDataChartView.h"
#include "PeakRangeColors.h"
#include "database/show/EnumMappings.h"
#include <QChart>
#include <QCursor>
#include <QGraphicsItem>
#include <QHelpEvent>
#include <QHBoxLayout>
#include <QLegend>
#include <QLegendMarker>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QTransform>
#include <QValueAxis>
#include <algorithm>
#include <functional>

// Both layers live with the chart. Range and selection updates never detach
// series or create Qt Charts graphics and legend items.
class RawDataPlotLayer final : public QGraphicsItem {
public:
  RawDataPlotLayer(QChart *chart, qreal z,
                   std::function<void(QPainter *)> paint)
      : QGraphicsItem(chart), m_paint(std::move(paint)) {
    setZValue(z);
    setAcceptedMouseButtons(Qt::NoButton);
    setAcceptHoverEvents(false);
  }
  QRectF boundingRect() const override { return m_rect; }
  void setPlotArea(const QRectF &rect) {
    if (m_rect != rect) {
      prepareGeometryChange();
      m_rect = rect;
    }
    update();
  }
  void paint(QPainter *painter, const QStyleOptionGraphicsItem *,
             QWidget *) override {
    painter->save();
    painter->setClipRect(m_rect);
    m_paint(painter);
    painter->restore();
  }

private:
  QRectF m_rect;
  std::function<void(QPainter *)> m_paint;
};

namespace {
QColor waveColor(ThemeMode theme, bool selected, bool hasSelection) {
  const bool dark = theme == ThemeMode::VsDark;
  const bool subdued = hasSelection && !selected;
  QColor color = subdued ? (dark ? QColor("#7797a5") : QColor("#7895a3"))
                         : (dark ? QColor("#60c9e8") : QColor("#29add3"));
  color.setAlphaF(subdued ? 0.45 : (selected ? 1.0 : 0.82));
  return color;
}
QColor peakFillColor(PeakType type, ThemeMode theme) {
  QColor color = PeakRangeColors::color(static_cast<int>(type));
  color.setAlphaF(theme == ThemeMode::VsDark ? 0.42 : 0.36);
  return color;
}
QColor peakLineColor(PeakType type, ThemeMode theme) {
  const QColor base = PeakRangeColors::color(static_cast<int>(type));
  QColor color =
      theme == ThemeMode::VsDark ? base.lighter(115) : base.darker(115);
  color.setAlphaF(0.72);
  return color;
}
} // namespace

RawDataChartView::RawDataChartView(QWidget *parent) : QWidget(parent) {
  auto *chart = new QChart;
  chart->setAnimationOptions(QChart::NoAnimation);
  chart->setBackgroundRoundness(0);
  m_view = new QChartView(chart, this);
  m_view->setRenderHint(QPainter::Antialiasing);
  m_view->setMouseTracking(true);
  m_view->viewport()->installEventFilter(this);
  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  layout->addWidget(m_view);

  m_axisX = new QValueAxis(chart);
  m_axisY = new QValueAxis(chart);
  m_axisX->setTitleText(tr("位置"));
  m_axisY->setTitleText(tr("信号强度"));
  m_axisX->setTickCount(9);
  m_axisY->setTickCount(9);
  chart->addAxis(m_axisX, Qt::AlignBottom);
  chart->addAxis(m_axisY, Qt::AlignLeft);
  // Qt Charts paints its grid at 2 and raw lines at 4. Ranges precede the
  // grid; the selected channels composite above every raw scan.
  m_rangeLayer = new RawDataPlotLayer(
      chart, 1.5, [this](QPainter *painter) { paintRanges(painter); });
  m_peakLayer = new RawDataPlotLayer(
      chart, 4.5, [this](QPainter *painter) { paintSelectedPeaks(painter); });
  connect(chart, &QChart::plotAreaChanged, this,
          &RawDataChartView::updatePlotLayers);
  for (auto *axis : {m_axisX, m_axisY})
    connect(axis, &QValueAxis::rangeChanged, this,
            &RawDataChartView::updatePlotLayers);
  updateAxes();
  updatePalette();
}

void RawDataChartView::setPeakVect(const QVector<PeakPo> &peaks) {
  clearHover();
  m_ranges = peaks;
  m_rangeLayer->update();
}

void RawDataChartView::setPointCount(int pointCount) {
  m_pointCount = std::max(1, pointCount);
  updateAxes();
}

void RawDataChartView::appendPlot(RawDataPlot plot) {
  ScanSeries scan;
  scan.plot = std::move(plot);
  scan.wave = new QLineSeries;
  scan.wave->replace(scan.plot.waveform);
  scan.wave->setName(QString::number(m_scans.size() + 1));
  auto *chart = m_view->chart();
  chart->addSeries(scan.wave);
  scan.wave->attachAxis(m_axisX);
  scan.wave->attachAxis(m_axisY);
  connect(scan.wave, &QLineSeries::hovered, this,
          [this, wave = scan.wave](const QPointF &point, bool visible) {
            updateWaveHover(wave, point, visible);
          });
  for (auto *marker : chart->legend()->markers(scan.wave))
    connect(marker, &QLegendMarker::clicked, this,
            [this, wave = scan.wave] { toggleScan(wave); });
  m_scans.append(std::move(scan));
}

void RawDataChartView::appendRawData(const SignalAnalysis &analysis) {
  appendPlot(buildRawDataPlot(analysis));
  updateAxes();
  updateSelection();
}

void RawDataChartView::replaceRawData(const QVector<SignalAnalysis> &analyses) {
  const int common = std::min(m_scans.size(), analyses.size());
  for (int row = 0; row < common; ++row) {
    auto &scan = m_scans[row];
    scan.plot = buildRawDataPlot(analyses[row]);
    scan.wave->replace(scan.plot.waveform);
  }
  while (m_scans.size() > analyses.size())
    removeScan(m_scans.size() - 1);
  for (int row = common; row < analyses.size(); ++row)
    appendPlot(buildRawDataPlot(analyses[row]));
  updateAxes();
  updateSelection();
}

void RawDataChartView::setCurrentRow(int row) {
  m_currentRow = row >= 0 && row < m_scans.size() ? row : -1;
  updateSelection();
}

void RawDataChartView::updateSelection() {
  clearHover();
  const QColor text =
      m_theme == ThemeMode::VsDark ? QColor("#d4d4d4") : QColor("#1e1e1e");
  for (int row = 0; row < m_scans.size(); ++row) {
    auto &scan = m_scans[row];
    const QColor color =
        waveColor(m_theme, row == m_currentRow, m_currentRow >= 0);
    scan.wave->setPen(QPen(color, 1, Qt::SolidLine));
    scan.wave->setVisible(scan.visible);
    scan.wave->setName(QString::number(row + 1));
    // Query chart-owned legend entries only while their series is attached.
    for (auto *marker : m_view->chart()->legend()->markers(scan.wave)) {
      marker->setVisible(true);
      marker->setLabel(QString::number(row + 1));
      QColor label = text, symbol = color;
      label.setAlphaF(scan.visible ? 1.0 : 0.4);
      symbol.setAlphaF(scan.visible ? 1.0 : 0.4);
      marker->setLabelBrush(label);
      marker->setBrush(symbol);
      marker->setPen(symbol);
    }
  }
  m_peakLayer->update();
}

void RawDataChartView::toggleScan(QLineSeries *wave) {
  for (auto &scan : m_scans)
    if (scan.wave == wave) {
      scan.visible = !scan.visible;
      break;
    }
  updateSelection();
}

void RawDataChartView::updateAxes() {
  uint32_t maximum = m_scans.isEmpty() ? 260000 : 0;
  int count = m_scans.isEmpty() ? m_pointCount : 1;
  for (const auto &scan : m_scans) {
    maximum = std::max(maximum, scan.plot.maximum);
    count = std::max(count, scan.plot.waveform.size());
  }
  if (!maximum)
    maximum = 260000;
  m_axisX->setRange(0, std::max(1, count - 1));
  m_axisY->setRange(0, std::max(1.0, maximum * 1.2));
  m_markerHalfHeight = maximum / 25; // Original integer division.
  updatePlotLayers();
}

void RawDataChartView::updatePlotLayers() {
  clearHover();
  const QRectF area = m_view->chart()->plotArea();
  m_rangeLayer->setPlotArea(area);
  m_peakLayer->setPlotArea(area);
}

QTransform RawDataChartView::plotTransform() const {
  const QRectF area = m_view->chart()->plotArea();
  const qreal scaleX = area.width() / (m_axisX->max() - m_axisX->min());
  const qreal scaleY = -area.height() / (m_axisY->max() - m_axisY->min());
  return {scaleX,
          0,
          0,
          scaleY,
          area.left() - m_axisX->min() * scaleX,
          area.bottom() - m_axisY->min() * scaleY};
}

void RawDataChartView::paintRanges(QPainter *painter) const {
  const QRectF area = m_view->chart()->plotArea();
  const auto transform = plotTransform();
  for (const auto &range : m_ranges) {
    if (range.startPos >= range.endPos)
      continue;
    QColor fill = PeakRangeColors::color(int(range.peakType));
    fill.setAlpha(m_theme == ThemeMode::VsDark ? 34 : 44);
    const qreal left = transform.map(QPointF(range.startPos, 0)).x();
    const qreal right = transform.map(QPointF(range.endPos, 0)).x();
    painter->fillRect(QRectF(left, area.top(), right - left, area.height()),
                      fill);
    QColor border = PeakRangeColors::color(int(range.peakType));
    border.setAlphaF(0.55);
    painter->setPen(QPen(border, 2, Qt::DotLine));
    painter->drawLine(QPointF(left, area.top()), QPointF(left, area.bottom()));
    painter->drawLine(QPointF(right, area.top()),
                      QPointF(right, area.bottom()));
  }
}

void RawDataChartView::paintSelectedPeaks(QPainter *painter) const {
  if (m_currentRow < 0 || !m_scans[m_currentRow].visible)
    return;
  const auto transform = plotTransform();
  for (const auto &peak : m_scans[m_currentRow].plot.peaks) {
    const QColor fill = peakFillColor(peak.type, m_theme);
    const QPen outline(peakLineColor(peak.type, m_theme), 1);
    if (!peak.negativeArea.isEmpty()) {
      QColor negativeFill = fill;
      negativeFill.setAlphaF(fill.alphaF() / 2);
      painter->fillPath(transform.map(peak.negativeArea),
                        QBrush(negativeFill, peak.pattern));
    }
    painter->setPen(outline);
    painter->setBrush(QBrush(fill, peak.pattern));
    painter->drawPath(transform.map(peak.positiveArea));
    if (peak.hasBaseline) {
      QColor baselineColor = outline.color();
      baselineColor.setAlphaF(0.5);
      painter->setPen(QPen(baselineColor, 1, Qt::DashLine));
      painter->drawLine(transform.map(peak.baseline));
    }
    if (peak.hasEndpointMarkers) {
      painter->setPen(outline);
      for (const auto &center : {peak.leftMarkerCenter, peak.rightMarkerCenter})
        painter->drawLine(
            transform.map(center - QPointF(0, m_markerHalfHeight)),
            transform.map(center + QPointF(0, m_markerHalfHeight)));
    }
  }
}

void RawDataChartView::removeScan(int row) {
  auto *wave = m_scans[row].wave;
  m_scans.remove(row);
  if (m_currentRow == row)
    m_currentRow = -1;
  else if (m_currentRow > row)
    --m_currentRow;
  m_view->chart()->removeSeries(wave);
  delete wave;
}

void RawDataChartView::removeOneRawData(int row) {
  if (row < 0 || row >= m_scans.size())
    return;
  removeScan(row);
  updateAxes();
  updateSelection();
}

void RawDataChartView::removeAllRawData() {
  while (!m_scans.isEmpty())
    removeScan(m_scans.size() - 1);
  updateAxes();
  updateSelection();
}

void RawDataChartView::applyTheme(ThemeMode theme) {
  m_theme = theme;
  updatePalette();
  updateSelection();
  m_rangeLayer->update();
}

void RawDataChartView::updatePalette() {
  const bool dark = m_theme == ThemeMode::VsDark;
  const QColor background = dark ? QColor("#1e1e1e") : QColor(Qt::white);
  const QColor plot = dark ? QColor("#252526") : QColor(Qt::white);
  const QColor text = dark ? QColor("#d4d4d4") : QColor("#1e1e1e");
  const QColor grid = dark ? QColor("#3f3f46") : QColor("#d0d0d0");
  const QColor axisLine = dark ? QColor("#d4d4d4") : QColor("#6b6b6b");
  const QColor minorGrid = dark ? QColor("#2f2f33") : QColor("#e4e4e4");
  auto *chart = m_view->chart();
  m_view->setBackgroundBrush(background);
  chart->setBackgroundBrush(background);
  chart->setPlotAreaBackgroundVisible(true);
  chart->setPlotAreaBackgroundBrush(plot);
  for (auto *axis : {m_axisX, m_axisY}) {
    axis->setLabelsColor(text);
    axis->setTitleBrush(text);
    axis->setLinePenColor(axisLine);
    axis->setGridLineColor(grid);
    axis->setMinorGridLineColor(minorGrid);
  }
  chart->legend()->setBackgroundVisible(false);
  chart->legend()->setLabelColor(text);
}

bool RawDataChartView::eventFilter(QObject *watched, QEvent *event) {
  if (watched == m_view->viewport()) {
    if (event->type() == QEvent::ToolTip) {
      const auto *help = static_cast<QHelpEvent *>(event);
      if (updateToolTip(help->pos(), help->globalPos(), true))
        return true;
    } else if (event->type() == QEvent::MouseMove && m_hoveredPeak >= 0) {
      const auto *mouse = static_cast<QMouseEvent *>(event);
      updateToolTip(mouse->pos(), mouse->globalPos(), false);
    } else if (event->type() == QEvent::Leave) {
      clearHover();
    }
  }
  return QWidget::eventFilter(watched, event);
}

int RawDataChartView::peakAt(const QPointF &chartPosition) const {
  if (m_currentRow < 0 || !m_scans[m_currentRow].visible)
    return -1;
  const auto area = m_view->chart()->plotArea();
  if (area.isEmpty() || !area.contains(chartPosition))
    return -1;

  constexpr qreal sampleMargin = 3;
  const QTransform inverse = plotTransform().inverted();
  const QPointF dataPoint = inverse.map(chartPosition);
  const QRectF sampleBox = inverse.mapRect(
      QRectF(chartPosition - QPointF(sampleMargin, sampleMargin),
             QSizeF(2 * sampleMargin, 2 * sampleMargin)));
  const auto &peaks = m_scans[m_currentRow].plot.peaks;
  for (int index = peaks.size() - 1; index >= 0; --index) {
    const auto &peak = peaks[index];
    if (peak.positiveArea.contains(dataPoint) ||
        peak.negativeArea.contains(dataPoint))
      return index;
    // Test actual samples for peaks with too little area to target easily.
    const auto first = std::lower_bound(
        peak.waveform.cbegin(), peak.waveform.cend(), sampleBox.left(),
        [](const QPointF &point, qreal x) { return point.x() < x; });
    for (auto it = first;
         it != peak.waveform.cend() && it->x() <= sampleBox.right(); ++it)
      if (sampleBox.contains(*it))
        return index;
  }
  return -1;
}

bool RawDataChartView::updateToolTip(const QPoint &position,
                                     const QPoint &globalPosition,
                                     bool showPeak) {
  auto *chart = m_view->chart();
  const QPointF chartPosition =
      chart->mapFromScene(m_view->mapToScene(position));
  const int hoveredPeak = peakAt(chartPosition);
  if (showPeak && hoveredPeak >= 0) {
    const auto &peak = m_scans[m_currentRow].plot.peaks[hoveredPeak];
    m_hoveredPeak = hoveredPeak;
    QToolTip::showText(globalPosition,
                       tr("%1\n取点数：%2\n除数：%3\n信号：%4")
                           .arg(EnumMappings::toText(peak.type))
                           .arg(peak.sampleCount)
                           .arg(peak.divisor, 0, 'g', 9)
                           .arg(peak.result, 0, 'g', 9),
                       m_view->viewport());
    return true;
  }
  if (m_hoveredPeak >= 0 && m_hoveredPeak != hoveredPeak) {
    m_hoveredPeak = -1;
    if (m_hoveredWave && chart->plotArea().contains(chartPosition))
      showCoordinates(chart->mapToValue(chartPosition, m_hoveredWave),
                      globalPosition);
    else
      QToolTip::hideText();
  }
  return false;
}

void RawDataChartView::updateWaveHover(QLineSeries *wave, const QPointF &point,
                                       bool visible) {
  if (visible) {
    m_hoveredWave = wave;
    if (m_hoveredPeak < 0)
      showCoordinates(point, QCursor::pos());
  } else if (m_hoveredWave == wave) {
    m_hoveredWave = nullptr;
    if (m_hoveredPeak < 0)
      QToolTip::hideText();
  }
}

void RawDataChartView::showCoordinates(const QPointF &point,
                                       const QPoint &globalPosition) {
  QToolTip::showText(
      globalPosition,
      tr("x = %1\ny = %2").arg(point.x(), 0, 'f', 0).arg(point.y(), 0, 'f', 0),
      m_view->viewport());
}

void RawDataChartView::clearHover() {
  if (m_hoveredPeak >= 0 || m_hoveredWave)
    QToolTip::hideText();
  m_hoveredPeak = -1;
  m_hoveredWave = nullptr;
}
