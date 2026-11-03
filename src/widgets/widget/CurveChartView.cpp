#include "CurveChartView.h"

#include <QAbstractAxis>
#include <QChart>
#include <QChartView>
#include <QColor>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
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

#include "database/po/FittingPo.h"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "ui_CurveChartView.h"

class XRangeSlider final : public QWidget {
public:
  explicit XRangeSlider(QWidget *parent = nullptr) : QWidget(parent) {
    setMinimumHeight(28);
  }

  std::function<void()> onChanged;

  int leftValue() const { return m_left; }
  int rightValue() const { return m_right; }
  bool lastMovedLeft() const { return m_dragLeft; }

  void setValues(int left, int right) {
    m_left = qBound(0, left, 999);
    m_right = qBound(m_left + 1, right, 1000);
    update();
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const int center = height() / 2;
    const int left = pixelAt(m_left);
    const int right = pixelAt(m_right);
    painter.setPen(Qt::NoPen);
    painter.setBrush(palette().mid().color());
    painter.drawRoundedRect(QRectF(9, center - 2, qMax(1, width() - 18), 4), 2, 2);
    painter.setBrush(palette().highlight().color());
    painter.drawRoundedRect(QRectF(left, center - 2, right - left, 4), 2, 2);
    painter.setPen(QPen(palette().windowText().color(), 1));
    painter.setBrush(palette().button().color());
    painter.drawEllipse(QPoint(left, center), 7, 7);
    painter.drawEllipse(QPoint(right, center), 7, 7);
  }

  void mousePressEvent(QMouseEvent *event) override {
    if (event->button() != Qt::LeftButton) return;
    m_dragLeft = std::abs(event->x() - pixelAt(m_left)) <=
                 std::abs(event->x() - pixelAt(m_right));
    moveHandle(event->x());
  }

  void mouseMoveEvent(QMouseEvent *event) override {
    if (event->buttons() & Qt::LeftButton) moveHandle(event->x());
  }

private:
  int pixelAt(int value) const {
    return 9 + qRound(qMax(1, width() - 18) * value / 1000.0);
  }

  void moveHandle(int pixel) {
    const int value = qBound(0, qRound((pixel - 9) * 1000.0 /
                                      qMax(1, width() - 18)), 1000);
    const int beforeLeft = m_left, beforeRight = m_right;
    if (m_dragLeft) m_left = qMin(value, m_right - 1);
    else m_right = qMax(value, m_left + 1);
    if (m_left == beforeLeft && m_right == beforeRight) return;
    update();
    if (onChanged) onChanged();
  }

  int m_left = 0;
  int m_right = 1000;
  bool m_dragLeft = true;
};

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
  auto *bar = new QWidget(this);
  auto *layout = new QHBoxLayout(bar);
  layout->setContentsMargins(4, 2, 4, 2);
  layout->setSpacing(6);
  layout->addWidget(new QLabel(tr("X 范围"), bar));

  auto makeInput = [bar]() {
    auto *input = new QDoubleSpinBox(bar);
    input->setDecimals(6);
    input->setRange(-1e12, 1e12);
    input->setButtonSymbols(QAbstractSpinBox::NoButtons);
    input->setKeyboardTracking(false);
    input->setMinimumWidth(86);
    input->setMaximumWidth(130);
    input->setEnabled(false);
    input->setToolTip(QObject::tr("允许输入线性范围之外的预览 X 值"));
    return input;
  };
  m_xMinEdit = makeInput();
  m_xMaxEdit = makeInput();
  m_rangeSlider = new XRangeSlider(bar);
  m_rangeSlider->setToolTip(tr("两个滑块只能在线性范围内拖动"));
  m_rangeSlider->setEnabled(false);
  layout->addWidget(m_xMinEdit);
  layout->addWidget(m_rangeSlider, 1);
  layout->addWidget(m_xMaxEdit);
  m_resetButton = new QPushButton(tr("重置"), bar);
  m_resetButton->setToolTip(tr("恢复定标点的默认显示范围"));
  m_resetButton->setEnabled(false);
  layout->addWidget(m_resetButton);
  ui->gridLayout->addWidget(bar, 1, 0);

  // Coalesce high-frequency mouse moves, without losing the last position.
  m_dragTimer = new QTimer(this);
  m_dragTimer->setSingleShot(true);
  m_dragTimer->setInterval(16);
  connect(m_dragTimer, &QTimer::timeout, this, &CurveChartView::updatePlot);

  const auto acceptInput = [this] {
    const double lo = m_xMinEdit->value();
    const double hi = m_xMaxEdit->value();
    if (!std::isfinite(lo) || !std::isfinite(hi) || !(lo < hi)) {
      syncRangeControls();
      return;
    }
    if (lo == m_viewMin && hi == m_viewMax) return;
    m_viewMin = lo;
    m_viewMax = hi;
    m_customRange = true;
    m_dragTimer->stop();
    syncRangeControls();
    updatePlot();
  };
  connect(m_xMinEdit, &QDoubleSpinBox::editingFinished, this, acceptInput);
  connect(m_xMaxEdit, &QDoubleSpinBox::editingFinished, this, acceptInput);
  connect(m_resetButton, &QPushButton::clicked, this, [this] {
    if (!m_model) return;
    m_viewMin = m_sampleMin;
    m_viewMax = m_sampleMax;
    m_customRange = false;
    m_dragTimer->stop();
    syncRangeControls();
    updatePlot();
  });

  m_rangeSlider->onChanged = [this] {
    if (!m_model || !(m_rangeMax > m_rangeMin)) return;
    const auto value = [this](int p) {
      return m_rangeMin + (m_rangeMax - m_rangeMin) * p / 1000.0;
    };
    if (m_rangeSlider->lastMovedLeft()) {
      const double x = value(m_rangeSlider->leftValue());
      if (x >= m_viewMax) { syncRangeControls(); return; }
      m_viewMin = x;
    } else {
      const double x = value(m_rangeSlider->rightValue());
      if (x <= m_viewMin) { syncRangeControls(); return; }
      m_viewMax = x;
    }
    m_customRange = true;
    syncRangeControls();
    if (!m_dragTimer->isActive()) m_dragTimer->start();
  };

  ui->chartView->setRenderHint(QPainter::Antialiasing);
  ui->chartView->setMouseTracking(true);
  ui->chartView->viewport()->setMouseTracking(true);
  ui->chartView->viewport()->installEventFilter(this);
  ui->chartView->setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);

  auto *chart = new QChart();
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

  m_noDataLabel = new QLabel(tr("当前区间无有效曲线"), ui->chartView->viewport());
  m_noDataLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  m_noDataLabel->setAlignment(Qt::AlignCenter);
  m_noDataLabel->adjustSize();
  m_noDataLabel->hide();

  applyChartPalette();
  updateTooltipStyle();
}

CurveChartView::~CurveChartView() { delete ui; }

void CurveChartView::applyTheme(ThemeMode theme) {
  if (theme == m_themeMode) return;
  m_themeMode = theme;
  applyChartPalette();
  updateTooltipStyle();
}

void CurveChartView::applyChartPalette() {
  QChart *chart = ui->chartView->chart();
  if (!chart) return;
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
      if (fragment) fragment->setPen(bases[k]->pen());

}

void CurveChartView::updateTooltipStyle() {
  if (!m_tipLabel) return;
  const bool dark = m_themeMode == ThemeMode::VsDark;
  m_tipLabel->setStyleSheet(dark
      ? QStringLiteral("QLabel { background: #303137; color: #f1f4f6;"
                       " border: 1px solid #52545a; border-radius: 5px;"
                       " font-size: 12px; }")
      : QStringLiteral("QLabel { background: #ffffff; color: #20252b;"
                       " border: 1px solid #d2d7dd; border-radius: 5px;"
                       " font-size: 12px; }"));
  m_noDataLabel->setStyleSheet(dark
      ? QStringLiteral("color: #b9bbc0; background: transparent;")
      : QStringLiteral("color: #6b7280; background: transparent;"));
}

void CurveChartView::hideHover() {
  if (!m_hasHover) return;
  m_hasHover = false;
  m_hoverSeries->clear();
  m_tipLabel->hide();
}

bool CurveChartView::eventFilter(QObject *obj, QEvent *ev) {
  if (obj == ui->chartView->viewport()) {
    if (ev->type() == QEvent::Leave) {
      hideHover();
    } else if (ev->type() == QEvent::Resize) {
      hideHover();
      m_noDataLabel->move(
          (ui->chartView->viewport()->width() - m_noDataLabel->width()) / 2,
          (ui->chartView->viewport()->height() - m_noDataLabel->height()) / 2);
    } else if (ev->type() == QEvent::MouseMove) {
      if (m_pointsData.isEmpty()) return QWidget::eventFilter(obj, ev);
      auto *mouse = static_cast<QMouseEvent *>(ev);
      QPointF picked;
      if (pickNearestPoint(mouse->pos(), picked) <= m_pickRadiusPx) {
        // Do not repeatedly clear/add an identical hover marker.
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

void CurveChartView::syncRangeControls() {
  const QSignalBlocker blockMin(m_xMinEdit);
  const QSignalBlocker blockMax(m_xMaxEdit);
  m_xMinEdit->setValue(m_viewMin);
  m_xMaxEdit->setValue(m_viewMax);
  if (m_rangeMax > m_rangeMin) {
    const auto position = [this](double x) {
      const double t = (x - m_rangeMin) / (m_rangeMax - m_rangeMin);
      return qRound(1000.0 * qBound(0.0, t, 1.0));
    };
    m_rangeSlider->setValues(position(m_viewMin), position(m_viewMax));
  }
}

void CurveChartView::setFitting(FittingPtr ptr) {
  m_dragTimer->stop();
  if (!ptr) { clearAll(); return; }
  auto model = ptr->toCalibModel();
  if (!model) { clearAll(); return; }
  std::vector<double> xs, ys;
  ptr->getCalibData(xs, ys);
  if (xs.empty() || xs.size() != ys.size()) { clearAll(); return; }

  QVector<QPointF> points;
  points.reserve(static_cast<int>(xs.size()));
  for (std::size_t i = 0; i < xs.size(); ++i)
    if (std::isfinite(xs[i]) && std::isfinite(ys[i]))
      points.append(QPointF(xs[i], ys[i]));
  if (points.isEmpty()) { clearAll(); return; }

  const auto minX = std::min_element(points.cbegin(), points.cend(),
          [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });
  const auto maxX = std::max_element(points.cbegin(), points.cend(),
          [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });
  const auto minY = std::min_element(points.cbegin(), points.cend(),
          [](const QPointF &a, const QPointF &b) { return a.y() < b.y(); });
  const auto maxY = std::max_element(points.cbegin(), points.cend(),
          [](const QPointF &a, const QPointF &b) { return a.y() < b.y(); });

  const double newXMin = minX->x(), newXMax = maxX->x();
  const bool reset = ptr != m_lastFitting || !m_rangeReady ||
      m_pointsData != points;
  m_lastFitting = ptr;
  m_model = std::move(model);
  if (reset) {
    m_viewMin = newXMin;
    m_viewMax = newXMax;
    m_customRange = false;
  }
  m_sampleMin = newXMin;
  m_sampleMax = newXMax;
  m_sampleYMin = minY->y();
  m_sampleYMax = maxY->y();
  m_pointsData = std::move(points);
  m_pointsSeries->replace(m_pointsData);
  m_rangeMin = ptr->m_lineMin;
  m_rangeMax = ptr->m_lineMax;
  m_rangeReady = true;
  const bool valid = std::isfinite(m_rangeMin) && std::isfinite(m_rangeMax) &&
                      m_rangeMax > m_rangeMin;
  m_rangeSlider->setEnabled(valid);
  m_xMinEdit->setEnabled(true);
  m_xMaxEdit->setEnabled(true);
  m_resetButton->setEnabled(true);
  syncRangeControls();
  hideHover();
  updatePlot();
}

void CurveChartView::updatePlot() {
  if (!m_model || !m_rangeReady) return;
  const double viewMin = m_viewMin;
  const double viewMax = m_viewMax;
  if (!(viewMax > viewMin)) return;
  const bool linearValid = std::isfinite(m_rangeMin) &&
      std::isfinite(m_rangeMax) && m_rangeMax > m_rangeMin;
  const int samples = m_customRange ? 240 : 50;
  double plotYMin = std::numeric_limits<double>::infinity();
  double plotYMax = -std::numeric_limits<double>::infinity();

  // Preserve discontinuities: a non-finite sample ends the current
  // polyline instead of joining two otherwise unrelated valid points.
  auto *chart = ui->chartView->chart();
  const auto updatePart = [&](QLineSeries *series, int group,
                              double lo, double hi) {
    QVector<QVector<QPointF>> runs;
    QVector<QPointF> run;
    if (hi > lo) {
      const int count = qBound(2, static_cast<int>(std::ceil(
          samples * (hi - lo) / (viewMax - viewMin))), samples);
      run.reserve(count + 1);
      for (int i = 0; i <= count; ++i) {
        const double x = lo + (hi - lo) * i / count;
        const double y = m_model->forward(x);
        if (!std::isfinite(y)) {
          if (!run.isEmpty()) runs.append(run);
          run.clear();
          continue;
        }
        run.append(QPointF(x, y));
        plotYMin = std::min(plotYMin, y);
        plotYMax = std::max(plotYMax, y);
      }
    }
    if (!run.isEmpty()) runs.append(run);
    if (runs.isEmpty()) series->clear();
    else series->replace(runs.first());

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
  const QString label = linearValid ? tr("线性范围")
                                    : tr("拟合曲线（线性范围无效）");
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
        if (fragment) fragment->clear();
  }

  const double width = viewMax - viewMin;
  auto *axisX = qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first());
  auto *axisY = qobject_cast<QValueAxis *>(chart->axes(Qt::Vertical).first());
  axisX->setRange(viewMin - width * 0.04, viewMax + width * 0.04);

  if (!m_customRange) {
    const double dy = (m_sampleYMax - m_sampleYMin) / 50.0;
    if (dy > 0) axisY->setRange(m_sampleYMin - 5 * dy, m_sampleYMax + 5 * dy);
    else axisY->setRange(m_sampleYMin - 1, m_sampleYMax + 1);
  } else {
    // Keep calibration points visible in Y even if outside the chosen X view.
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
      axisY->setRange(m_sampleYMin - 0.1 * span,
                      m_sampleYMax + 0.1 * span);
    }
  }
  const bool emptyRange = m_customRange &&
      !std::isfinite(plotYMin) && !std::isfinite(plotYMax);
  m_noDataLabel->setVisible(emptyRange);
  if (emptyRange)
    m_noDataLabel->move(
        (ui->chartView->viewport()->width() - m_noDataLabel->width()) / 2,
        (ui->chartView->viewport()->height() - m_noDataLabel->height()) / 2);
  // The hover marker is independent of curve redraw and stays green.
  hideHover();
}

void CurveChartView::clearAll() {
  m_dragTimer->stop();
  m_lastFitting.clear();
  m_model.reset();
  m_rangeReady = false;
  m_customRange = false;
  m_pointsData.clear();
  m_linearSeries->clear();
  m_extraLeftSeries->clear();
  m_extraRightSeries->clear();
  m_pointsSeries->clear();
  for (auto &group : m_curveFragments)
    for (const auto &fragment : group)
      if (fragment) fragment->clear();
  m_noDataLabel->hide();
  hideHover();
  m_rangeSlider->setEnabled(false);
  m_xMinEdit->setEnabled(false);
  m_xMaxEdit->setEnabled(false);
  m_resetButton->setEnabled(false);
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
    if (!chart->plotArea().contains(pos)) continue;
    const double distance = std::hypot(pos.x() - chartPos.x(),
                                       pos.y() - chartPos.y());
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
  if (!m_tipLabel) return;
  const QPoint anchor = dataToView(dataPt).toPoint();
  const QRect bounds = ui->chartView->viewport()->rect();
  if (!bounds.contains(anchor)) { hideHover(); return; }
  m_tipLabel->setText(tr("浓度 X    %1\n反应度 Y  %2")
      .arg(dataPt.x(), 0, 'g', 9).arg(dataPt.y(), 0, 'g', 9));
  m_tipLabel->adjustSize();
  // Prefer right/above; flip at the edges like a normal chart tooltip.
  QPoint pos(anchor.x() + 14, anchor.y() - m_tipLabel->height() - 12);
  if (pos.x() + m_tipLabel->width() > bounds.right() - 6)
    pos.setX(anchor.x() - m_tipLabel->width() - 14);
  if (pos.y() < bounds.top() + 6) pos.setY(anchor.y() + 14);
  pos.setX(qBound(bounds.left() + 4, pos.x(),
                  std::max(bounds.left() + 4,
                           bounds.right() - m_tipLabel->width() - 4)));
  pos.setY(qBound(bounds.top() + 4, pos.y(),
                  std::max(bounds.top() + 4,
                           bounds.bottom() - m_tipLabel->height() - 4)));
  m_tipLabel->move(pos);
  m_tipLabel->show();
}
