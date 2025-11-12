#ifndef RAWDATACHARTVIEW_H
#define RAWDATACHARTVIEW_H

#include <QChartGlobal>
#include <QChartView>
#include <QLineSeries>
#include <QWidget>

#include "Database/Po/ItemPo.h"
#include "Settings/SysCfg.h"

QT_CHARTS_USE_NAMESPACE

QT_CHARTS_BEGIN_NAMESPACE
class QValueAxis;
QT_CHARTS_END_NAMESPACE

class RawDataChartView : public QWidget {
  Q_OBJECT
public:
  explicit RawDataChartView(QWidget *parent = nullptr);

  void setPeakVect(PeakPtrVect peakVect);
  void appendRawData(const std::vector<uint16_t> &rawSignal,
                     const std::vector<uint16_t> &peakPos);
  void applyTheme(ThemeMode theme);

  void removeAllRawData();
  void removeOneRawData(int row);

  void drawPeakRanges();
  void applyChartPalette();

private slots:
  void handleMarkerClicked();

private:
  // —— 新增：缓存坐标轴，减少反复查询 —— //
  QChartView *m_chartView = nullptr;
  QtCharts::QValueAxis *m_axisX = nullptr;
  QtCharts::QValueAxis *m_axisY = nullptr;

  QVector<QLineSeries *> m_rangeSeries;
  QMap<PeakType, PeakPtr> m_peakMap;

  struct SerialDat {
    QList<QAbstractSeries *> m_allSeries;
  };
  QVector<SerialDat> m_seriesDatVect;
  QMap<QLegendMarker *, QList<QAbstractSeries *>> m_seriesGroup;
  ThemeMode m_themeMode = ThemeMode::VsDark;

  // —— 新增：统一重算 Y 轴 —— //
  void recalcYAxis(bool keepPrevUpperBound);
};

#endif // RAWDATACHARTVIEW_H
