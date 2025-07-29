#ifndef MEASPAGEWGT_H
#define MEASPAGEWGT_H

#include <QChartGlobal>
#include <QWidget>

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
  void frameReady(TcpSocket::EventType event, Instruction instruction,
                  QByteArray data);

  void on_btnMeasure_clicked();

 private:
  void initUi();
  void initNetWork();

 private:
  Ui::MeasPageWgt *ui;

  QVector<RawDataPtr> m_rawDataPtrVect;
};

#endif  // MEASPAGEWGT_H
