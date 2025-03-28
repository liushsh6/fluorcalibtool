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
    m_verticalLine->setPen(QPen(Qt::blue, 1, Qt::DashLine));
    m_verticalLine->hide();
    chart()->scene()->addItem(m_verticalLine);

    m_coordText = new QGraphicsTextItem();
    m_coordText->setDefaultTextColor(Qt::blue);
    m_coordText->hide();
    chart()->scene()->addItem(m_coordText);
  }

 protected:
  void mouseMoveEvent(QMouseEvent* event) override {
    // 获取鼠标在图表坐标系中的位置
    QPointF mousePos = mapToScene(event->pos());
    QPointF chartPos = chart()->mapToValue(mousePos);

    if (chart()->axes(Qt::Horizontal).size() == 0 ||
        chart()->axes(Qt::Vertical).size() == 0)
      return;

    // 获取 X 轴和 Y 轴（需转换为具体轴类型）
    QValueAxis* xAxis =
        qobject_cast<QValueAxis*>(chart()->axes(Qt::Horizontal).first());
    QValueAxis* yAxis =
        qobject_cast<QValueAxis*>(chart()->axes(Qt::Vertical).first());
    if (!xAxis || !yAxis) return;  // 确保轴存在

    qreal xMin = xAxis->min();
    qreal xMax = xAxis->max();
    qreal yMin = yAxis->min();
    qreal yMax = yAxis->max();

    // 如果鼠标在图表范围内，显示垂直线和坐标
    if (chartPos.x() >= xMin && chartPos.x() <= xMax) {
      // 创建垂直线（从 Y 轴底部到顶部）
      QLineF line(chartPos.x(), yMin, chartPos.x(), yMax);

      // 转换线条的起点和终点到场景坐标
      QPointF start = chart()->mapToPosition(line.p1());
      QPointF end = chart()->mapToPosition(line.p2());
      QLineF sceneLine(start.x(), start.y(), end.x(), end.y());

      qDebug() << start << end << line;

      m_verticalLine->setLine(sceneLine);
      m_verticalLine->show();

      // 更新文本标签位置
      m_coordText->setPlainText(QString("X: %1").arg(chartPos.x(), 0, 'f', 2));
      QPointF textPos = chart()->mapToPosition(QPointF(chartPos.x(), yMax));
      m_coordText->setPos(textPos.x() + 5, textPos.y() + 5);
      m_coordText->show();
    } else {
      m_verticalLine->hide();
      m_coordText->hide();
    }

    QChartView::mouseMoveEvent(event);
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
