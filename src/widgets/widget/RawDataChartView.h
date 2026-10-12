#ifndef RAWDATACHARTVIEW_H
#define RAWDATACHARTVIEW_H

#include <QChartGlobal>
#include <QChartView>
#include <QLineSeries>
#include <QWidget>
#include <QPair>
class QGraphicsSimpleTextItem;

#include "database/po/ItemPo.h"
#include "settings/SysCfg.h"

QT_CHARTS_USE_NAMESPACE

QT_CHARTS_BEGIN_NAMESPACE
class QValueAxis;
class QAreaSeries;
class QLegendMarker;
class QAbstractSeries;
QT_CHARTS_END_NAMESPACE

class RawDataChartView : public QWidget {
  Q_OBJECT
public:
  explicit RawDataChartView(QWidget *parent = nullptr);

  // 1) 设置峰区间（C、T1、T2、T3），用红色虚线隔开
  void setPeakVect(PeakPtrVect peakVect);

  // 设置采样点数，并同步 X 轴显示范围
  void setPointCount(int pointCount);

  // 2) 追加一条原始数据 + 峰位置（rawSignal: y 值，peakPos: 峰索引）
  void appendRawData(const std::vector<uint16_t> &rawSignal,
                     const QVector<QPair<PeakType, uint16_t>> &peakPos,
                     bool removeBaseline = false);

  // 4) 设置峰值算法显示效果：0 峰值法(斜线填充)，1/2 面积法(纯红填充)
  void setPeakAlgor(int algor);

  // 5) 设置当前选中行（由外部表格选中行驱动）
  void setCurrentRow(int row);

  // 7) 深色 / 浅色主题
  void applyTheme(ThemeMode theme);

  // 3) 删除数据
  void removeAllRawData();
  void removeOneRawData(int row);

  // 1) 手动重画峰区间（一般 setPeakVect 里会自动调）
  void drawPeakRanges();
  void applyChartPalette();

  void setShowOnlySelectedArea(bool on);

private slots:
  void handleMarkerClicked(); // 图例点击，控制显隐
  void handleSeriesHovered(const QPointF &point,
                           bool state); // 鼠标悬停显示坐标

private:
  QChartView *m_chartView = nullptr;
  QtCharts::QValueAxis *m_axisX = nullptr;
  QtCharts::QValueAxis *m_axisY = nullptr;

  QVector<QLineSeries *> m_rangeSeries; // 峰区间红色虚线
  QMap<PeakType, PeakPtr> m_peakMap;
  QVector<QPair<PeakType, QGraphicsSimpleTextItem *>> m_rangeLabels;
  void refreshPeakLabels();

  struct SerialDat {
    std::vector<uint16_t> rawSignal;
    QVector<QPair<PeakType, uint16_t>> peakPos;
    bool removeBaseline = false;

    QLineSeries *wave = nullptr;     // 蓝色原始波形
    QVector<QAreaSeries *> fills;    // 峰区填充（每个峰一个 area）
    QLegendMarker *marker = nullptr; // 图例 marker（整条波形）
  };
  QVector<SerialDat> m_seriesDatVect;
  QMap<QLegendMarker *, int> m_markerToRow; // marker -> 行号

  void rebuildPeakFills(SerialDat &dat);

  ThemeMode m_themeMode = ThemeMode::VsDark;
  int m_peakAlgor = 0;   // 0:峰值法 1:全面积 2:半高面积
  int m_currentRow = -1; // 当前选中行
  bool m_showOnlySelectedArea = false;

  // —— 统一重算 Y 轴 —— //
  void recalcYAxis(bool keepPrevUpperBound);

  // —— 统一更新样式（主题 / 选中 / 算法） —— //
  void refreshSeriesStyles();

  QColor waveColor(bool selected) const;
  QBrush fillBrush(bool selected) const;
  QPen borderPen(bool selected) const;

  // 清理多余 legend marker，避免重复图例
  void cleanupLegend();
};

#endif // RAWDATACHARTVIEW_H
