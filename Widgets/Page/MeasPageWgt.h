#ifndef MEASPAGEWGT_H
#define MEASPAGEWGT_H

#include <QAbstractSocket>
#include <QChartGlobal>
#include <QItemSelection>
#include <QLegendMarker>
#include <QLineSeries>
#include <QStandardItemModel>
#include <QWidget>
#include <vector>

#include "Public/NetWork/Frame/InstrDef.h"
#include "Public/NetWork/TcpSocket.h"

const uint c_algoNum = 16;

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE
namespace Ui {
class MeasPageWgt;
}

class MeasPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit MeasPageWgt(QWidget *parent = nullptr);
  ~MeasPageWgt();

  void showEvent(QShowEvent *e) override;
  void hideEvent(QHideEvent *e) override;

 private slots:
  void stateChanged(QAbstractSocket::SocketState sta);
  void frameReady(TcpSocket::EventType event, Instruction instruction,
                  QByteArray data);
  void handleMarkerClicked();
  void onSelectModel(const QItemSelection &selected,
                     const QItemSelection &deselected);

 private slots:
  void on_btnStartMeasure_clicked();

  void on_btnClear_clicked();

  void on_btnCalcResult_clicked();

  void on_btnRemoveRow_clicked();

 private:
  Ui::MeasPageWgt *ui;

  int m_testTimes = 0;
  QStandardItemModel *m_dataModel;
  QStandardItemModel *m_resultModel;
  QStandardItemModel *m_statisModel;

  struct SerialDat {
    QList<QAbstractSeries *> m_allSeries;
    std::array<double, c_algoNum> m_resultArr;
  };
  std::vector<SerialDat> m_seriesDatVect;

  QMap<QLegendMarker *, QList<QAbstractSeries *>> m_seriesGroup;

  // std::vector<QList<QAbstractSeries *>> m_seriesVect;
  // std::vector<std::array<double, c_algoNum>> m_resultVectVect;
};

#endif  // MEASPAGEWGT_H
