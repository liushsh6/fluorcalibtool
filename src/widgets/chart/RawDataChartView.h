#pragma once

#include "RawDataPlotModel.h"
#include "database/po/PeakPo.h"
#include "settings/SysCfg.h"
#include <QChartView>
#include <QLineSeries>
#include <QWidget>

QT_CHARTS_USE_NAMESPACE
QT_CHARTS_BEGIN_NAMESPACE
class QValueAxis;
QT_CHARTS_END_NAMESPACE
class RawDataPlotLayer;
class QPainter;
class QTransform;

class RawDataChartView : public QWidget {
  Q_OBJECT
public:
  explicit RawDataChartView(QWidget *parent = nullptr);
  void setPeakVect(const QVector<PeakPo> &peaks);
  void setPointCount(int pointCount);
  void appendRawData(const SignalAnalysis &analysis);
  void replaceRawData(const QVector<SignalAnalysis> &analyses);
  void setCurrentRow(int row);
  void applyTheme(ThemeMode theme);
  void removeAllRawData();
  void removeOneRawData(int row);

private:
  struct ScanSeries {
    QLineSeries *wave = nullptr;
    RawDataPlot plot;
    bool visible = true;
  };

  void appendPlot(RawDataPlot plot);
  void removeScan(int row);
  void updateAxes();
  void updateSelection();
  void updatePalette();
  void updatePlotLayers();
  void paintRanges(QPainter *painter) const;
  void paintSelectedPeaks(QPainter *painter) const;
  QTransform plotTransform() const;
  void toggleScan(QLineSeries *wave);
  bool eventFilter(QObject *watched, QEvent *event) override;
  int peakAt(const QPointF &chartPosition) const;
  bool updateToolTip(const QPoint &position, const QPoint &globalPosition,
                     bool showPeak);
  void updateWaveHover(QLineSeries *wave, const QPointF &point, bool visible);
  void showCoordinates(const QPointF &point, const QPoint &globalPosition);
  void clearHover();

  QChartView *m_view = nullptr;
  QValueAxis *m_axisX = nullptr;
  QValueAxis *m_axisY = nullptr;
  RawDataPlotLayer *m_rangeLayer = nullptr;
  RawDataPlotLayer *m_peakLayer = nullptr;
  QVector<PeakPo> m_ranges;
  QVector<ScanSeries> m_scans;
  int m_pointCount = 600;
  int m_currentRow = -1;
  int m_hoveredPeak = -1;
  QLineSeries *m_hoveredWave = nullptr;
  qreal m_markerHalfHeight = 0;
  ThemeMode m_theme = ThemeMode::VsDark;
};
