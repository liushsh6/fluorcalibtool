#include "StripRangeWgt.h"
#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QSvgRenderer>
#include <QStringList>
#include <QtGlobal>
namespace {
constexpr int kGripInset = 78;
// Recessed assay strip; the translucent search windows float above it.
constexpr int kStripInsetY = 5;
constexpr int kEndInsetX = 13;
const QColor colors[] = {QColor("#76bbd0"), QColor("#d6a261"),
                         QColor("#ae99df"), QColor("#8abfa1")};
}
StripRangeWgt::StripRangeWgt(QWidget *parent) : QWidget(parent) {
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setFixedHeight(96);
  setFocusPolicy(Qt::StrongFocus);
  setMouseTracking(true);
}
QSize StripRangeWgt::sizeHint() const { return QSize(680, 96); }
void StripRangeWgt::setData(int pointCount, const QVector<Range> &ranges) {
  m_pointCount = qMax(0, pointCount);
  m_ranges = ranges;
  if (m_selected >= m_ranges.size()) m_selected = -1;
  if (m_dragIndex >= m_ranges.size()) { m_drag = Drag::None; m_dragIndex = -1; }
  update();
}
void StripRangeWgt::setEditable(bool editable) {
  if (m_editable == editable) return;
  m_editable = editable;
  if (!editable) {
    m_drag = Drag::None;
    m_dragIndex = -1;
    m_selected = -1;
    unsetCursor();
  }
  setToolTip(editable ? tr("拖动色块移动搜索区间，拖动两侧把手调整边界") : QString());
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
  if (m_pointCount <= 0 || inner.width() <= 0) return {};
  const qreal start = inner.left() + inner.width() *
                      qBound(0, range.start, m_pointCount) / m_pointCount;
  const qreal end = inner.left() + inner.width() *
                    qBound(0, range.end, m_pointCount) / m_pointCount;
  return QRectF(start, 26, qMax(qreal(0), end - start), 52);
}
int StripRangeWgt::pointAt(qreal x) const {
  const QRectF inner = innerRect();
  if (m_pointCount <= 0 || inner.width() <= 0) return 0;
  return qRound(qBound(qreal(0), (x - inner.left()) / inner.width(),
                       qreal(1)) * m_pointCount);
}
void StripRangeWgt::paintEvent(QPaintEvent *) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  const bool dark = qApp->property("app.themeMode").toString() != QLatin1String("light");
  painter.fillRect(rect(), dark ? QColor("#31363b") : QColor("#f6f6f6"));
  const QRectF outer = outerRect();
  // Dark outer shell and light strip form separate visual layers.
  // The deeper left and right tips are end caps, not border strokes.
  painter.setPen(Qt::NoPen);
  painter.setBrush(QColor("#a6aeb5"));
  painter.drawRoundedRect(outer, 6, 6);

  const QRectF content = outer.adjusted(kEndInsetX, kStripInsetY,
                                        -kEndInsetX, -kStripInsetY);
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
    painter.setPen(dark ? QColor("#bec7cd") : QColor("#52616d"));
    painter.drawText(inner, Qt::AlignCenter, tr("请选择项目"));
    return;
  }
  QFont font = painter.font();
  font.setPixelSize(12);
  font.setBold(true);
  painter.setFont(font);
  const QStringList names{QStringLiteral("C"), QStringLiteral("T1"),
                          QStringLiteral("T2"), QStringLiteral("T3")};
  for (int i = 0; i < m_ranges.size(); ++i) {
    const Range &range = m_ranges[i];
    if (range.start < 0 || range.end > m_pointCount || range.start >= range.end) continue;
    const QRectF r = rangeRect(range);
    const QColor color = colors[i % 4];
    QColor fill = color; fill.setAlpha(80);
    painter.fillRect(r, fill);
    painter.setPen(color);
    painter.drawText(QRectF(r.center().x()-30, 4, 60, 17), Qt::AlignCenter,
                     i < names.size() ? names[i] : QString::number(i));
    if (!m_editable) continue;
    painter.setPen(QPen(color, i == m_selected ? 2 : 1, Qt::DashLine));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(r, 3, 3);
    painter.setPen(Qt::NoPen); painter.setBrush(color);
    painter.drawRoundedRect(QRectF(r.left()-4, r.center().y()-9, 8, 18), 2, 2);
    painter.drawRoundedRect(QRectF(r.right()-4, r.center().y()-9, 8, 18), 2, 2);
  }
}
StripRangeWgt::Hit StripRangeWgt::hitAt(const QPointF &point) const {
  if (!m_editable || m_pointCount <= 0) return {};
  QVector<int> order;
  if (m_selected >= 0 && m_selected < m_ranges.size()) order.append(m_selected);
  for (int i=m_ranges.size()-1; i>=0; --i) if(i!=m_selected) order.append(i);
  for (int i : order) {
    const Range range = m_ranges[i];
    if (range.start < 0 || range.end > m_pointCount || range.start >= range.end) continue;
    const QRectF r=rangeRect(range);
    if (point.y()<r.top() || point.y()>r.bottom()) continue;
    if (qAbs(point.x()-r.left())<=8) return {i,Drag::Left};
    if (qAbs(point.x()-r.right())<=8) return {i,Drag::Right};
    if (point.x()>r.left() && point.x()<r.right()) return {i,Drag::Move};
  }
  return {};
}
bool StripRangeWgt::changeRange(int index,int start,int end) {
  if(!m_editable || index<0 || index>=m_ranges.size() ||
     start<0 || start>=end || end>m_pointCount) return false;
  Range &range=m_ranges[index];
  if(range.start==start && range.end==end) return false;
  range={start,end};
  update();
  emit rangeEdited(index,start,end);
  return true;
}
void StripRangeWgt::mousePressEvent(QMouseEvent *event) {
  if(event->button()!=Qt::LeftButton) { QWidget::mousePressEvent(event); return; }
  const Hit hit=hitAt(event->localPos());
  if(hit.index<0) { QWidget::mousePressEvent(event); return; }
  m_selected=hit.index; m_dragIndex=hit.index; m_drag=hit.mode;
  m_dragOrigin=m_ranges[hit.index];
  m_dragStartPoint=pointAt(event->localPos().x());
  setFocus(Qt::MouseFocusReason); update(); event->accept();
}
void StripRangeWgt::mouseMoveEvent(QMouseEvent *event) {
  if(m_drag==Drag::None || m_dragIndex<0) {
    const Hit hit=hitAt(event->localPos());
    if(hit.index<0) unsetCursor();
    else setCursor(hit.mode==Drag::Move?Qt::SizeAllCursor:Qt::SizeHorCursor);
    return;
  }
  const int delta=pointAt(event->localPos().x())-m_dragStartPoint;
  int start=m_dragOrigin.start,end=m_dragOrigin.end;
  if(m_drag==Drag::Move) {
    const int width=end-start;
    start=qBound(0,start+delta,m_pointCount-width);
    end=start+width;
  } else if(m_drag==Drag::Left) start=qBound(0,start+delta,end-1);
  else if(m_drag==Drag::Right) end=qBound(start+1,end+delta,m_pointCount);
  changeRange(m_dragIndex,start,end);
  event->accept();
}
void StripRangeWgt::mouseReleaseEvent(QMouseEvent *event) {
  if(event->button()==Qt::LeftButton && m_drag!=Drag::None) {
    mouseMoveEvent(event);
    m_drag=Drag::None; m_dragIndex=-1;
    event->accept(); return;
  }
  QWidget::mouseReleaseEvent(event);
}
void StripRangeWgt::keyPressEvent(QKeyEvent *event) {
  if(!m_editable || m_selected<0 || m_selected>=m_ranges.size() ||
     (event->key()!=Qt::Key_Left && event->key()!=Qt::Key_Right)) {
    QWidget::keyPressEvent(event); return;
  }
  const int delta=(event->key()==Qt::Key_Right?1:-1)*
                  ((event->modifiers()&Qt::ShiftModifier)?10:1);
  const Range range=m_ranges[m_selected];
  if(event->modifiers()&Qt::ControlModifier)
    changeRange(m_selected,qBound(0,range.start+delta,range.end-1),range.end);
  else if(event->modifiers()&Qt::AltModifier)
    changeRange(m_selected,range.start,qBound(range.start+1,range.end+delta,m_pointCount));
  else {
    const int start=qBound(0,range.start+delta,m_pointCount-(range.end-range.start));
    changeRange(m_selected,start,start+(range.end-range.start));
  }
  event->accept();
}
void StripRangeWgt::leaveEvent(QEvent *event) {
  if(m_drag==Drag::None) unsetCursor();
  QWidget::leaveEvent(event);
}
