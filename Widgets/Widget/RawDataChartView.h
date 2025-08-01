#ifndef RAWDATACHARTVIEW_H
#define RAWDATACHARTVIEW_H

#include <QChartGlobal>
#include <QChartView>
#include <QLineSeries>
#include <QWidget>

#include "Database/Po/ItemPo.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

class RawDataChartView : public QWidget {
  Q_OBJECT
 public:
  explicit RawDataChartView(QWidget *parent = nullptr);

  void setPeakVect(PeakPtrVect peakVect);
  void appendRawData(const std::vector<uint16_t> &rawSignal,
                     const std::vector<uint16_t> &peakPos, int maxVal);

  void removeAllRawData();
  void removeOneRawData(int row);

  // private:
  void drawPeakRanges();

 private slots:
  void handleMarkerClicked();

 private:
  QChartView *m_chartView;

  QVector<QLineSeries *> m_rangeSeries;
  QMap<PeakType, PeakPtr> m_peakMap;

  struct SerialDat {
    QList<QAbstractSeries *> m_allSeries;
    // std::array<double, c_algoNum> m_resultArr;
  };
  QVector<SerialDat> m_seriesDatVect;
  QMap<QLegendMarker *, QList<QAbstractSeries *>> m_seriesGroup;
};

#endif  // RAWDATACHARTVIEW_H
