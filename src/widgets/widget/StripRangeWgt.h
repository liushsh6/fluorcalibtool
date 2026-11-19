#ifndef STRIPRANGEWGT_H
#define STRIPRANGEWGT_H
#include <QWidget>
#include <QVector>

class StripRangeWgt final : public QWidget {
  Q_OBJECT
public:
  struct Range {
    int start = 0;
    int end = 0;
  };
  explicit StripRangeWgt(QWidget *parent = nullptr);
  QSize sizeHint() const override;
  void setData(int pointCount, const QVector<Range> &ranges);
  void setEditable(bool editable);
signals:
  void rangePreviewed(int index, int start, int end);
  void rangeCommitted(int index, int start, int end);

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void keyPressEvent(QKeyEvent *) override;
  void leaveEvent(QEvent *) override;
  void focusOutEvent(QFocusEvent *) override;
  void hideEvent(QHideEvent *) override;

private:
  enum class Drag { None, Move, Left, Right };
  struct Hit {
    int index = -1;
    Drag mode = Drag::None;
  };
  QRectF outerRect() const;
  QRectF innerRect() const;
  QRectF rangeRect(const Range &range) const;
  int pointAt(qreal x) const;
  Hit hitAt(const QPointF &pos) const;
  Range draggedRange(qreal x) const;
  bool changeRange(int index, int start, int end);
  void cancelDrag();
  QVector<Range> m_ranges;
  int m_pointCount = 0;
  bool m_editable = false;
  int m_selected = -1;
  int m_dragIndex = -1;
  int m_dragStartPoint = 0;
  Range m_dragOrigin;
  Drag m_drag = Drag::None;
};
#endif
