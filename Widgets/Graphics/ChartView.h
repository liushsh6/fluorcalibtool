#ifndef CHARTVIEW_H
#define CHARTVIEW_H

#include <QGraphicsLineItem>
#include <QGraphicsTextItem>
#include <QtCharts>

class ChartView : public QChartView {
  Q_OBJECT
 public:
  ChartView(QWidget* parent = nullptr) : QChartView(parent) {
    // 初始化垂直线和文本标签
    m_verticalLine = new QGraphicsLineItem();
    m_verticalLine->setPen(QPen(Qt::red, 1));
    m_verticalLine->hide();
    m_verticalLine->setZValue(100);
    chart()->scene()->addItem(m_verticalLine);

    m_coordText = new QGraphicsTextItem();
    m_coordText->setDefaultTextColor(Qt::black);
    m_coordText->hide();
    m_coordText->setZValue(101);
    chart()->scene()->addItem(m_coordText);
  }

 protected:
  void mouseMoveEvent(QMouseEvent* event) override {
    // 获取鼠标在图表坐标系中的位置
    QPointF mousePos = mapToScene(event->pos());
    QPointF chartPos = chart()->mapToValue(event->pos());

    if (chart()->axes(Qt::Horizontal).size() == 0 ||
        chart()->axes(Qt::Vertical).size() == 0)
      return;

    // 获取 X 轴和 Y 轴（需转换为具体轴类型）
    QValueAxis* xAxis =
        qobject_cast<QValueAxis*>(chart()->axes(Qt::Horizontal).first());
    QValueAxis* yAxis =
        qobject_cast<QValueAxis*>(chart()->axes(Qt::Vertical).first());
    if (!xAxis || !yAxis) return;  // 确保轴存在

    m_verticalLine->setLine(event->x(), 0, event->x(), this->height());

    // 更新文本标签位置
    m_coordText->setPlainText(QString("X: %1").arg(chartPos.x(), 0, 'f', 2));
    // QPointF textPos = chart()->mapToPosition(mousePos);
    // m_coordText->setPos(textPos.x() + 5, textPos.y() + 5);
    m_coordText->setPos(mousePos.x() + 5, mousePos.y() - 5);

    QChartView::mouseMoveEvent(event);
  }

  void enterEvent(QEvent* event) override {
    m_coordText->show();
    m_verticalLine->show();
    QChartView::enterEvent(event);
  }

  void leaveEvent(QEvent* event) override {
    // 鼠标离开时隐藏元素
    m_verticalLine->hide();
    m_coordText->hide();
    QChartView::leaveEvent(event);
  }

 private:
  QGraphicsLineItem* m_verticalLine;
  QGraphicsTextItem* m_coordText;
};

#endif  // CHARTVIEW_H
