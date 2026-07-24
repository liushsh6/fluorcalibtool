#ifndef CHARTVIEW_H
#define CHARTVIEW_H

#include <QGraphicsLineItem>
#include <QGraphicsTextItem>
#include <QtCharts>

class ChartView : public QChartView {
  Q_OBJECT
 public:
  ChartView(QWidget* parent = nullptr);

 protected:
  void mouseMoveEvent(QMouseEvent* event) override;
  void enterEvent(QEvent* event) override;
  void leaveEvent(QEvent* event) override;

 private:
  QGraphicsLineItem* m_verticalLine;
  QGraphicsTextItem* m_coordText;
};

#endif  // CHARTVIEW_H
