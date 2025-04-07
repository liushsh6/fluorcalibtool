#ifndef EDITPAGEWGT_H
#define EDITPAGEWGT_H

#include <QAbstractSocket>
#include <QButtonGroup>
#include <QChartGlobal>
#include <QGraphicsScene>
#include <QMap>
#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/PeakValuePo.h"
#include "Public/NetWork/Frame/InstrDef.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class EditPageWgt;
}

class EditPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit EditPageWgt(QWidget *parent = nullptr);
  ~EditPageWgt();

  void showEvent(QShowEvent *e) override;
  void hideEvent(QHideEvent *e) override;

 private:
  void createChart();
  void createSocket();
  void createDataGui();

  void updateViewToModel();

 private slots:
  void stateChanged(QAbstractSocket::SocketState sta);
  void frameReady(Instruction instruction, QByteArray data);

 private slots:
  void onCardTypeBtnClicked(QAbstractButton *btn, bool checked);
  void on_cbxIsTop_toggled(bool checked);
  void on_cbxIsBootom_toggled(bool checked);
  void on_cbbPeakType_currentIndexChanged(int index);
  void on_btnSave_clicked();
  void on_btnStartMeasure_clicked();

  void on_sbxColle_valueChanged(int arg1);

 private:
  Ui::EditPageWgt *ui;
  QGraphicsScene *m_scene;

  QButtonGroup *m_cardTypeBtns;
  QStandardItemModel *m_peakModel;

  int m_testTimes;
};

#endif  // EDITPAGEWGT_H
