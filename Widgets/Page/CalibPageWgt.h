#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QChartView>
#include <QStandardItemModel>
#include <QTableView>
#include <QTcpSocket>
#include <QWidget>

#include "Database/Po/ItemPo.h"
#include "NetWork/Frame/InstrDef.h"
#include "Widgets/Reagent/ItemEditWgt.h"
#include "Widgets/Reagent/ItemGraphWgt.h"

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

  void showEvent(QShowEvent *e) override;
  void hideEvent(QHideEvent *e) override;

 private:
  void createChart();
  void createSocket();
  void createDataGui();

  void setItemEditData(const ItemPtr itemPtr);
  void setRangeAdd(QTableView *view, QStandardItemModel *model);
  void setRangeSub(QTableView *view);

  void updateViewToModel();

  QString calParaStr(const std::vector<double> &paraVect,
                     const std::vector<QString> &paramNameVect);

  void getItemData(ItemPtr itemPtr);

 private slots:
  void stateChanged(QAbstractSocket::SocketState sta);

  void frameReady(Instruction instruction, QByteArray buf);

 private slots:
  void on_btnStartMeasure_clicked();

  void on_cbbCalibType_currentIndexChanged(int index);

  void on_btnCalcCalibCurve_clicked();

  void on_btnAddRow_clicked();

  void on_btnDelRow_clicked();

  void on_btnSave_clicked();

  void on_cbbDecimalT1_currentIndexChanged(int index);

  void on_cbbVerifyItemSel_currentIndexChanged(int index);

 private:
  Ui::CalibPageWgt *ui;

  QStandardItemModel *m_rangeModelT1;
  QStandardItemModel *m_rangeModelT2;
  QStandardItemModel *m_rangeModelT3;
  QStandardItemModel *m_calibModel;
  QStandardItemModel *m_verifyModel;

  struct ItemWgt {
    QString m_name;
    ItemEditWgt *m_toolWgt;
    ItemGraphWgt *m_graphWgt;
  };
  QMap<ItemPo::ItemType, ItemWgt> m_itemWgtMap;
};

#endif  // CALIBPAGEWGT_H
