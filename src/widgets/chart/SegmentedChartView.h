#pragma once

#include <QChart>
#include <QChartView>
#include <QColor>
#include <QCoreApplication>
#include <QEvent>
#include <QLineSeries>
#include <QMouseEvent>
#include <QPen>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

QT_CHARTS_USE_NAMESPACE

// Interactive preview promoted in SegmentConfigDlg.ui.
class SegmentedChartView final : public QChartView {
  Q_DECLARE_TR_FUNCTIONS(SegmentedChartView)
public:
  explicit SegmentedChartView(QWidget *parent = nullptr) : QChartView(parent) {
    setMouseTracking(true);
    viewport()->setMouseTracking(true);
  }

  std::function<void(int, double)> onMove;
  std::function<std::vector<double>()> currentKnots;
  void setCurve(QLineSeries *curve) { m_curve = curve; }

  void setGuides(const QVector<QLineSeries *> &guides) {
    m_guides = guides;
    if (m_guides.isEmpty() && m_active < 0) {
      setHovered(-1);
      return;
    }
    if (m_hovered >= m_guides.size())
      m_hovered = -1;
    updateGuideAppearance();
  }

protected:
  void mousePressEvent(QMouseEvent *event) override {
    const int index = hitTest(event->pos());
    if (event->button() == Qt::LeftButton && index >= 0) {
      m_active = index;
      setHovered(index);
      event->accept();
      return;
    }
    QChartView::mousePressEvent(event);
  }

  void mouseMoveEvent(QMouseEvent *event) override {
    if (m_active >= 0 && m_curve && onMove) {
      const QPointF pos = chart()->mapFromScene(mapToScene(event->pos()));
      onMove(m_active, chart()->mapToValue(pos, m_curve).x());
      setHovered(m_active);
      event->accept();
      return;
    }
    QChartView::mouseMoveEvent(event);
    setHovered(hitTest(event->pos()));
  }

  void mouseReleaseEvent(QMouseEvent *event) override {
    if (m_active >= 0 && event->button() == Qt::LeftButton) {
      m_active = -1;
      setHovered(hitTest(event->pos()));
      event->accept();
      return;
    }
    QChartView::mouseReleaseEvent(event);
  }

  bool viewportEvent(QEvent *event) override {
    if (event->type() == QEvent::Leave && m_active < 0)
      setHovered(-1);
    return QChartView::viewportEvent(event);
  }

private:
  int hitTest(const QPoint &viewPos) const {
    if (!m_curve || !currentKnots || !onMove)
      return -1;
    const QPointF pos = chart()->mapFromScene(mapToScene(viewPos));
    if (!chart()->plotArea().contains(pos))
      return -1;
    const auto knots = currentKnots();
    int nearest = -1;
    double distance = 12.0;
    for (int i = 0; i < int(knots.size()); ++i) {
      const double x =
          chart()->mapToPosition(QPointF(knots[size_t(i)], 0), m_curve).x();
      const double delta = std::abs(x - pos.x());
      if (delta < distance) {
        nearest = i;
        distance = delta;
      }
    }
    return nearest;
  }

  void setHovered(int index) {
    if (m_hovered != index) {
      m_hovered = index;
      updateGuideAppearance();
      if (index >= 0 && currentKnots) {
        const auto knots = currentKnots();
        if (index < int(knots.size()))
          viewport()->setToolTip(tr("拖动调整分段点 %1（浓度：%2）")
                                     .arg(index + 1)
                                     .arg(knots[size_t(index)], 0, 'g', 8));
      } else {
        viewport()->setToolTip(QString());
      }
    }
    if (index >= 0)
      viewport()->setCursor(Qt::SizeHorCursor);
    else
      viewport()->unsetCursor();
  }

  void updateGuideAppearance() {
    for (int i = 0; i < m_guides.size(); ++i) {
      const bool hovered = i == (m_active >= 0 ? m_active : m_hovered);
      QPen pen(hovered ? QColor("#f3b342") : QColor("#d19537"),
               hovered ? 2.7 : 1.3);
      pen.setStyle(Qt::DashLine);
      m_guides[i]->setPen(pen);
    }
  }

  QLineSeries *m_curve = nullptr; // Owned by QChart.
  QVector<QLineSeries *> m_guides;
  int m_active = -1;
  int m_hovered = -1;
};
