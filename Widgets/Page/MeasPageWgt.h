#ifndef MEASPAGEWGT_H
#define MEASPAGEWGT_H

#include <QChartGlobal>
#include <QItemSelection>
#include <QLegendMarker>
#include <QStandardItemModel>
#include <QWidget>

#include "Algorithm/Fluor/SignalAnalyzer.h"
#include "Database/Po/RawDataPo.h"
#include "Public/NetWork/Frame/InstrDef.h"
#include "Public/NetWork/TcpSocket.h"
#include "Widgets/Widget/IPageWidget.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class MeasPageWgt;
}

class MeasPageWgt : public IPageWidget {
  Q_OBJECT

 public:
  explicit MeasPageWgt(QWidget *parent = nullptr);
  ~MeasPageWgt();

  void onEnter(EPageModel) override;

 private slots:
  void onSwitchRawData();
  void onSelectModel(const QItemSelection &selected,
                     const QItemSelection &deselected);

  void frameReady(TcpSocket::EventType e, Instruction instr, QByteArray dat);

  void on_btnMeasure_clicked();

  void on_btnClearAll_clicked();

  void on_btnDelRows_clicked();

 private:
  void initUi();
  void initModel();
  void initNetWork();

  void appendRawData(QByteArray rawData, CalculateType calcType);
  QString rawDataIndex(int si = -1, int st = -1, int sb = -1);

 private:
  Ui::MeasPageWgt *ui;
  QStandardItemModel *m_dataModel;
  QStandardItemModel *m_resultModel;
  QStandardItemModel *m_statisModel;

  int m_runTimes = 0;
  SignalAnalyzer m_signalAnalyzer;
  QMap<QString, QVector<RawDataPtr>> m_rawDataMap;

  QVector<RawDataPtr> m_delRawDataVect;
};

#endif  // MEASPAGEWGT_H
