#include "StripRangeWgt.h"
#include "database/show/EnumMappings.h"
#include "widgets/chart/PeakRangeColors.h"
#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStringList>
#include <QStyleOption>
#include <QSvgRenderer>
#include <QtGlobal>
#include <algorithm>
#include <limits>
namespace {
constexpr int kGripInset = 78;
// Recessed assay strip; the translucent search windows float above it.
constexpr int kStripInsetY = 5;
constexpr int kEndInsetX = 13;
} // namespace
StripRangeWgt::StripRangeWgt(QWidget *parent) : QWidget(parent) {
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setFixedHeight(96);
  setFocusPolicy(Qt::StrongFocus);
  setMouseTracking(true);
}
QSize StripRangeWgt::sizeHint() const { return QSize(680, 96); }
void StripRangeWgt::setData(int pointCount, const QVector<Range> &ranges) {
  cancelDrag();
  m_pointCount = qMax(0, pointCount);
  m_ranges = ranges;
  if (m_selected >= m_ranges.size())
    m_selected = -1;
  update();
}
void StripRangeWgt::setEditable(bool editable) {
  if (m_editable == editable)
    return;
  m_editable = editable;
  if (!editable) {
    cancelDrag();
    m_selected = -1;
    unsetCursor();
  }
  setToolTip(editable ? tr("拖动色块移动搜索区间，拖动两侧把手调整边界")
                      : QString());
  update();
}
QRectF StripRangeWgt::outerRect() const {
  return QRectF(16, 33, qMax(0, width() - 32), 39);
}
QRectF StripRangeWgt::innerRect() const {
  return outerRect().adjusted(30, kStripInsetY, -kGripInset, -kStripInsetY);
}
QRectF StripRangeWgt::rangeRect(const Range &range) const {
  const QRectF inner = innerRect();
  if (m_pointCount <= 0 || inner.width() <= 0)
    return {};
  const qreal start = inner.left() + inner.width() *
                                         qBound(0, range.start, m_pointCount) /
                                         m_pointCount;
  const qreal end = inner.left() + inner.width() *
                                       qBound(0, range.end, m_pointCount) /
                                       m_pointCount;
  return QRectF(start, 26, qMax(qreal(0), end - start), 52);
}
int StripRangeWgt::pointAt(qreal x) const {
  const QRectF inner = innerRect();
  if (m_pointCount <= 0 || inner.width() <= 0)
    return 0;
  return qRound(qBound(qreal(0), (x - inner.left()) / inner.width(), qreal(1)) *
                m_pointCount);
}
void StripRangeWgt::paintEvent(QPaintEvent *) {
  QPainter painter(this);
  QStyleOption option;
  option.initFrom(this);
  style()->drawPrimitive(QStyle::PE_Widget, &option, &painter, this);
  painter.setRenderHint(QPainter::Antialiasing);
  const bool dark =
      qApp->property("app.themeMode").toString() != QLatin1String("light");
  const QRectF outer = outerRect();
  // Dark outer shell and light strip form separate visual layers.
  // The deeper left and right tips are end caps, not border strokes.
  painter.setPen(Qt::NoPen);
  painter.setBrush(QColor("#a6aeb5"));
  painter.drawRoundedRect(outer, 6, 6);

  const QRectF content =
      outer.adjusted(kEndInsetX, kStripInsetY, -kEndInsetX, -kStripInsetY);
  const QRectF inner = innerRect();
  const QRectF head(content.left(), content.top(),
                    qMax(qreal(0), inner.left() - content.left()),
                    content.height());
  const QRectF grip(inner.right(), content.top(),
                    qMax(qreal(0), content.right() - inner.right()),
                    content.height());
  painter.fillRect(content, QColor("#f4efe5"));
  painter.fillRect(head, QColor("#bac1c1"));
  painter.fillRect(grip, QColor("#bac1c1"));
  static QSvgRenderer handIcon(QStringLiteral(":/Res/icon/StripGripHand.svg"));
  if (handIcon.isValid() && grip.width() >= 40) {
    painter.save();
    painter.translate(grip.center());
    painter.rotate(-90); // Horizontal hand, finger pointing into the strip.
    handIcon.render(&painter, QRectF(-15, -15, 30, 30));
    painter.restore();
  }
  if (m_ranges.isEmpty() || m_pointCount <= 0) {
    painter.setPen(QColor("#52616d"));
    painter.drawText(inner, Qt::AlignCenter, tr("请选择项目"));
    return;
  }
  QFont font = painter.font();
  font.setPixelSize(12);
  font.setBold(true);
  painter.setFont(font);
  QVector<QRectF> labels;
  for (int i = 0; i < m_ranges.size(); ++i) {
    const Range &range = m_ranges[i];
    if (range.start < 0 || range.end > m_pointCount || range.start >= range.end)
      continue;
    const QRectF r = rangeRect(range);
    const QColor color = PeakRangeColors::color(i);
    QColor fill = color;
    fill.setAlpha(80);
    painter.fillRect(r, fill);
    const QString name = EnumMappings::toText(static_cast<PeakType>(i));
    const qreal labelWidth = painter.fontMetrics().horizontalAdvance(name) + 8;
    const qreal preferredLeft = r.center().x() - labelWidth / 2;
    QVector<qreal> candidates{preferredLeft};
    for (const auto &placed : labels) {
      candidates.append(placed.right() + 4);
      candidates.append(placed.left() - labelWidth - 4);
    }
    QRectF labelRect(preferredLeft, 4, labelWidth, 17);
    qreal distance = std::numeric_limits<qreal>::max();
    for (const qreal candidate : candidates) {
      const QRectF rect(
          qBound(qreal(0), candidate, qMax(qreal(0), width() - labelWidth)), 4,
          labelWidth, 17);
      const bool overlaps = std::any_of(
          labels.cbegin(), labels.cend(),
          [&](const QRectF &placed) { return rect.intersects(placed); });
      const qreal delta = qAbs(rect.left() - preferredLeft);
      if (!overlaps && delta < distance) {
        labelRect = rect;
        distance = delta;
      }
    }
    labels.append(labelRect);
    painter.setPen(PeakRangeColors::labelColor(i, dark));
    painter.drawText(labelRect, Qt::AlignCenter, name);
    if (!m_editable)
      continue;
    painter.setPen(QPen(color, i == m_selected ? 2 : 1, Qt::DashLine));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(r, 3, 3);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(r.left() - 4, r.center().y() - 9, 8, 18), 2,
                            2);
    painter.drawRoundedRect(QRectF(r.right() - 4, r.center().y() - 9, 8, 18), 2,
                            2);
  }
}
StripRangeWgt::Hit StripRangeWgt::hitAt(const QPointF &point) const {
  if (!m_editable || m_pointCount <= 0)
    return {};
  QVector<int> order;
  if (m_selected >= 0 && m_selected < m_ranges.size())
    order.append(m_selected);
  for (int i = m_ranges.size() - 1; i >= 0; --i)
    if (i != m_selected)
      order.append(i);
  for (int i : order) {
    const Range range = m_ranges[i];
    if (range.start < 0 || range.end > m_pointCount || range.start >= range.end)
      continue;
    const QRectF r = rangeRect(range);
    if (point.y() < r.top() || point.y() > r.bottom())
      continue;
    if (qAbs(point.x() - r.left()) <= 8)
      return {i, Drag::Left};
    if (qAbs(point.x() - r.right()) <= 8)
      return {i, Drag::Right};
    if (point.x() > r.left() && point.x() < r.right())
      return {i, Drag::Move};
  }
  return {};
}
bool StripRangeWgt::changeRange(int index, int start, int end) {
  if (!m_editable || index < 0 || index >= m_ranges.size() || start < 0 ||
      start >= end || end > m_pointCount)
    return false;
  Range &range = m_ranges[index];
  if (range.start == start && range.end == end)
    return false;
  range = {start, end};
  update();
  emit rangePreviewed(index, start, end);
  return true;
}
void StripRangeWgt::cancelDrag() {
  if (m_drag == Drag::None)
    return;
  const int index = m_dragIndex;
  const Range origin = m_dragOrigin;
  const Range preview = m_ranges[index];
  m_drag = Drag::None;
  m_dragIndex = -1;
  m_ranges[index] = origin;
  update();
  if (preview.start != origin.start || preview.end != origin.end)
    emit rangePreviewed(index, origin.start, origin.end);
}
void StripRangeWgt::mousePressEvent(QMouseEvent *event) {
  if (event->button() != Qt::LeftButton) {
    QWidget::mousePressEvent(event);
    return;
  }
  const Hit hit = hitAt(event->localPos());
  if (hit.index < 0) {
    QWidget::mousePressEvent(event);
    return;
  }
  m_selected = hit.index;
  m_dragIndex = hit.index;
  m_drag = hit.mode;
  m_dragOrigin = m_ranges[hit.index];
  m_dragStartPoint = pointAt(event->localPos().x());
  setFocus(Qt::MouseFocusReason);
  update();
  event->accept();
}
void StripRangeWgt::mouseMoveEvent(QMouseEvent *event) {
  if (m_drag == Drag::None || m_dragIndex < 0) {
    const Hit hit = hitAt(event->localPos());
    if (hit.index < 0)
      unsetCursor();
    else
      setCursor(hit.mode == Drag::Move ? Qt::SizeAllCursor : Qt::SizeHorCursor);
    return;
  }
  const Range range = draggedRange(event->localPos().x());
  changeRange(m_dragIndex, range.start, range.end);
  event->accept();
}
StripRangeWgt::Range StripRangeWgt::draggedRange(qreal x) const {
  const int delta = pointAt(x) - m_dragStartPoint;
  int start = m_dragOrigin.start, end = m_dragOrigin.end;
  if (m_drag == Drag::Move) {
    const int width = end - start;
    start = qBound(0, start + delta, m_pointCount - width);
    end = start + width;
  } else if (m_drag == Drag::Left)
    start = qBound(0, start + delta, end - 1);
  else if (m_drag == Drag::Right)
    end = qBound(start + 1, end + delta, m_pointCount);
  return {start, end};
}
void StripRangeWgt::mouseReleaseEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton && m_drag != Drag::None) {
    const int index = m_dragIndex;
    const Range range = draggedRange(event->localPos().x());
    const Range preview = m_ranges[index];
    const bool changed =
        range.start != m_dragOrigin.start || range.end != m_dragOrigin.end;
    m_ranges[index] = range;
    m_drag = Drag::None;
    m_dragIndex = -1;
    update();
    if (preview.start != range.start || preview.end != range.end)
      emit rangePreviewed(index, range.start, range.end);
    if (changed)
      emit rangeCommitted(index, range.start, range.end);
    event->accept();
    return;
  }
  QWidget::mouseReleaseEvent(event);
}
void StripRangeWgt::keyPressEvent(QKeyEvent *event) {
  if (event->key() == Qt::Key_Escape && m_drag != Drag::None) {
    cancelDrag();
    event->accept();
    return;
  }
  if (!m_editable || m_selected < 0 || m_selected >= m_ranges.size() ||
      (event->key() != Qt::Key_Left && event->key() != Qt::Key_Right)) {
    QWidget::keyPressEvent(event);
    return;
  }
  cancelDrag();
  const int delta = (event->key() == Qt::Key_Right ? 1 : -1) *
                    ((event->modifiers() & Qt::ShiftModifier) ? 10 : 1);
  const Range range = m_ranges[m_selected];
  bool changed = false;
  if (event->modifiers() & Qt::ControlModifier)
    changed = changeRange(
        m_selected, qBound(0, range.start + delta, range.end - 1), range.end);
  else if (event->modifiers() & Qt::AltModifier)
    changed =
        changeRange(m_selected, range.start,
                    qBound(range.start + 1, range.end + delta, m_pointCount));
  else {
    const int start = qBound(0, range.start + delta,
                             m_pointCount - (range.end - range.start));
    changed = changeRange(m_selected, start, start + (range.end - range.start));
  }
  if (changed) {
    const Range committed = m_ranges[m_selected];
    emit rangeCommitted(m_selected, committed.start, committed.end);
  }
  event->accept();
}
void StripRangeWgt::leaveEvent(QEvent *event) {
  if (m_drag == Drag::None)
    unsetCursor();
  QWidget::leaveEvent(event);
}
void StripRangeWgt::focusOutEvent(QFocusEvent *event) {
  cancelDrag();
  QWidget::focusOutEvent(event);
}
void StripRangeWgt::hideEvent(QHideEvent *event) {
  cancelDrag();
  QWidget::hideEvent(event);
}
