#include "RawDataChartView.h"
#include "PeakRangeColors.h"
#include <QChart>
#include <QCursor>
#include <QGraphicsItem>
#include <QHBoxLayout>
#include <QLegend>
#include <QLegendMarker>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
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
          &RawDataChartView::showCoordinates);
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
  const QRectF area = m_view->chart()->plotArea();
  m_rangeLayer->setPlotArea(area);
  m_peakLayer->setPlotArea(area);
}

QPointF RawDataChartView::plotPosition(const QPointF &point) const {
  const QRectF area = m_view->chart()->plotArea();
  return {area.left() + (point.x() - m_axisX->min()) * area.width() /
                            (m_axisX->max() - m_axisX->min()),
          area.bottom() - (point.y() - m_axisY->min()) * area.height() /
                              (m_axisY->max() - m_axisY->min())};
}

void RawDataChartView::paintRanges(QPainter *painter) const {
  const QRectF area = m_view->chart()->plotArea();
  for (const auto &range : m_ranges) {
    if (range.startPos >= range.endPos)
      continue;
    QColor fill = PeakRangeColors::color(int(range.peakType));
    fill.setAlpha(m_theme == ThemeMode::VsDark ? 34 : 44);
    const qreal left = plotPosition(QPointF(range.startPos, 0)).x();
    const qreal right = plotPosition(QPointF(range.endPos, 0)).x();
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
  for (const auto &peak : m_scans[m_currentRow].plot.peaks) {
    QPainterPath path;
    if (!peak.waveform.isEmpty()) {
      path.moveTo(plotPosition(peak.waveform.first()));
      for (int i = 1; i < peak.waveform.size(); ++i)
        path.lineTo(plotPosition(peak.waveform[i]));
      for (auto it = peak.baseline.crbegin(); it != peak.baseline.crend(); ++it)
        path.lineTo(plotPosition(*it));
      path.closeSubpath();
    }
    painter->setPen(QPen(peakLineColor(peak.type, m_theme), 1));
    painter->setBrush(QBrush(peakFillColor(peak.type, m_theme), peak.pattern));
    painter->drawPath(path);
    if (peak.hasEndpointMarkers)
      for (const auto &center : {peak.leftMarkerCenter, peak.rightMarkerCenter})
        painter->drawLine(
            plotPosition(center - QPointF(0, m_markerHalfHeight)),
            plotPosition(center + QPointF(0, m_markerHalfHeight)));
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

void RawDataChartView::showCoordinates(const QPointF &point, bool visible) {
  if (visible)
    QToolTip::showText(QCursor::pos(),
                       tr("x = %1\ny = %2")
                           .arg(point.x(), 0, 'f', 0)
                           .arg(point.y(), 0, 'f', 0),
                       m_view);
  else
    QToolTip::hideText();
}
