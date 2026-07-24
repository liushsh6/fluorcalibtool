#ifndef CURVECHARTVIEW_H
#define CURVECHARTVIEW_H

#include <QChartGlobal>
#include <QLabel>
#include <QPointer>
#include <QScatterSeries>
#include <QValueAxis>
#include <QWidget>

#include "database/po/SubItemPo.h"  // FittingPtr
#include "settings/SysCfg.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE
namespace Ui {
class CurveChartView;
}
QT_END_NAMESPACE

class CurveChartView : public QWidget {
  Q_OBJECT
 public:
  explicit CurveChartView(QWidget* parent = nullptr);
  ~CurveChartView() override;

  void setFitting(FittingPtr ptr);
  void clearAll();
  void applyTheme(ThemeMode theme);

 protected:
  bool eventFilter(QObject* obj, QEvent* ev) override;

 private:
  // helpers
  void ensureHoverHelpers(QValueAxis* axisX, QValueAxis* axisY);
  void hideHover();
  void showTipAt(const QPointF& dataPt);  // 数据→显示标签
  int pickNearestPoint(const QPoint& viewPos,
                       QPointF& pickedDataPt);       // 选择最近点
  QPointF dataToView(const QPointF& data) const;     // 数据→view 坐标
  QPointF viewToChart(const QPoint& viewPos) const;  // view→chart 坐标
  void applyChartPalette();
  void updateTooltipStyle();

 private:
  Ui::CurveChartView* ui{nullptr};

  // 数据与图元
  QPointer<QScatterSeries> m_pointsSeries;  // 原始散点
  QPointer<QScatterSeries> m_hoverSeries;   // 高亮点
  QVector<QPointF> m_pointsData;            // 散点缓存（用于拾取）

  // 覆盖层标签（不在 scene）
  QLabel* m_tipLabel{nullptr};

  // 参数
  int m_pickRadiusPx{12};  // 拾取半径
  int m_labelPadding{6};
  int m_labelRadius{6};
  ThemeMode m_themeMode{ThemeMode::VsDark};
};

#endif  // CURVECHARTVIEW_H
