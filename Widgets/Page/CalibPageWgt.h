#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QStandardItemModel>
#include <QTcpSocket>
#include <QWidget>

#include "NetWork/Frame/InstrDef.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE
namespace Ui {
class CalibPageWgt;
}

class CalibPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit CalibPageWgt(QWidget *parent = nullptr);
  ~CalibPageWgt();

 private:
  void createSocket();
  void createDataGui();

 private slots:
  void on_btnStartMeasure_clicked();

  void on_pushButton_clicked();

 private slots:
  void stateChanged(QAbstractSocket::SocketState sta);

  void frameReady(Instruction instruction, QByteArray buf);

 private:
  Ui::CalibPageWgt *ui;

  QStandardItemModel *m_rangeModelT1;
  QStandardItemModel *m_rangeModelT2;
  QStandardItemModel *m_rangeModelT3;
  QStandardItemModel *m_calibModel;
};

#endif  // CALIBPAGEWGT_H
