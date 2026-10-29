#ifndef CURVECHARTVIEW_H
#define CURVECHARTVIEW_H

#include <QChartGlobal>
#include <array>
#include <QLineSeries>
#include <QLabel>
#include <QPointer>
#include <QScatterSeries>
#include <QValueAxis>
#include <QWidget>
#include <memory>

#include "database/po/SubItemPo.h"  // FittingPtr
#include "settings/SysCfg.h"

class XRangeSlider;
class QDoubleSpinBox;
class QPushButton;
class QTimer;
namespace calibfit { class PcModelAdapter; }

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
  void updatePlot();
  void syncRangeControls();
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
  QPointer<QLineSeries> m_linearSeries;
  QPointer<QLineSeries> m_extraLeftSeries;
  QPointer<QLineSeries> m_extraRightSeries;
  std::array<QVector<QPointer<QLineSeries>>, 3> m_curveFragments;
  QPointer<QScatterSeries> m_pointsSeries;
  QPointer<QScatterSeries> m_hoverSeries;
  QVector<QPointF> m_pointsData;
  QPointF m_hoveredPoint;
  bool m_hasHover{false};
  std::shared_ptr<calibfit::PcModelAdapter> m_model;

  // 覆盖层标签（不在 scene）
  QLabel* m_tipLabel{nullptr};
  QLabel* m_noDataLabel{nullptr};

  // 绘图 X 范围仅用于预览，不写入定标参数。
  XRangeSlider* m_rangeSlider{nullptr};
  QDoubleSpinBox* m_xMinEdit{nullptr};
  QDoubleSpinBox* m_xMaxEdit{nullptr};
  QPushButton* m_resetButton{nullptr};
  QTimer* m_dragTimer{nullptr};
  FittingPtr m_lastFitting;
  bool m_rangeReady{false};
  bool m_customRange{false};
  double m_rangeMin{0.0};
  double m_rangeMax{1.0};
  double m_viewMin{0.0};
  double m_viewMax{1.0};
  double m_sampleMin{0.0};
  double m_sampleMax{0.0};
  double m_sampleYMin{0.0};
  double m_sampleYMax{0.0};

  // 参数
  int m_pickRadiusPx{12};  // 拾取半径
  int m_labelPadding{6};
  int m_labelRadius{6};
  ThemeMode m_themeMode{ThemeMode::VsDark};
};

#endif  // CURVECHARTVIEW_H
