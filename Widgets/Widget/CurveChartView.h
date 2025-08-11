#ifndef CURVECHARTVIEW_H
#define CURVECHARTVIEW_H

#include <QChartGlobal>
#include <QScatterSeries>
#include <QWidget>

#include "Database/Po/SubItemPo.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class CurveChartView;
}

class CurveChartView : public QWidget {
  Q_OBJECT

 public:
  explicit CurveChartView(QWidget *parent = nullptr);
  ~CurveChartView();

  void setFitting(FittingPtr ptr);
  void clearAll();

 private:
  Ui::CurveChartView *ui;
};

#endif  // CURVECHARTVIEW_H
