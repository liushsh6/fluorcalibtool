#pragma once

#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <functional>

// Custom range selector promoted in CurveChartView.ui.
class XRangeSlider final : public QWidget {
public:
  explicit XRangeSlider(QWidget *parent = nullptr) : QWidget(parent) {}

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
    painter.drawRoundedRect(QRectF(9, center - 2, qMax(1, width() - 18), 4), 2,
                            2);
    painter.setBrush(palette().highlight().color());
    painter.drawRoundedRect(QRectF(left, center - 2, right - left, 4), 2, 2);
    painter.setPen(QPen(palette().windowText().color(), 1));
    painter.setBrush(palette().button().color());
    painter.drawEllipse(QPoint(left, center), 7, 7);
    painter.drawEllipse(QPoint(right, center), 7, 7);
  }

  void mousePressEvent(QMouseEvent *event) override {
    if (event->button() != Qt::LeftButton)
      return;
    m_dragLeft = std::abs(event->x() - pixelAt(m_left)) <=
                 std::abs(event->x() - pixelAt(m_right));
    moveHandle(event->x());
  }

  void mouseMoveEvent(QMouseEvent *event) override {
    if (event->buttons() & Qt::LeftButton)
      moveHandle(event->x());
  }

private:
  int pixelAt(int value) const {
    return 9 + qRound(qMax(1, width() - 18) * value / 1000.0);
  }

  void moveHandle(int pixel) {
    const int value =
        qBound(0, qRound((pixel - 9) * 1000.0 / qMax(1, width() - 18)), 1000);
    const int beforeLeft = m_left, beforeRight = m_right;
    if (m_dragLeft)
      m_left = qMin(value, m_right - 1);
    else
      m_right = qMax(value, m_left + 1);
    if (m_left == beforeLeft && m_right == beforeRight)
      return;
    update();
    if (onChanged)
      onChanged();
  }

  int m_left = 0;
  int m_right = 1000;
  bool m_dragLeft = true;
};
