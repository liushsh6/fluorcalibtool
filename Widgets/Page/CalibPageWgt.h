#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QChartView>
#include <QStandardItemModel>
#include <QTableView>
#include <QTcpSocket>
#include <QWidget>

#include "Database/Po/ItemPo.h"
#include "Database/Po/SampPo.h"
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
  void createDataGui();

  // void setItemEditData(const ItemPtr itemPtr);
  // void setRangeAdd(QTableView *view, QStandardItemModel *model);
  // void setRangeSub(QTableView *view);

  void updateViewToModel();

 private slots:

  void updataSampData(ItemPo::ItemType itemType, long sampIndex);

  // void sampDataShow(SampPtrVect vect, SampPo::SampleType sType);

  void decimalChanged(int dec);

  void handleMarkerClicked();

 private slots:

  // void on_cbbCalibType_currentIndexChanged(int index);

  void on_btnCalcCalibCurve_clicked();

  void on_btnAddRow_clicked();

  void on_btnDelRow_clicked();

  void on_btnSave_clicked();

  void on_btnClear_clicked();

  void on_btnCalcSlob_clicked();

  void on_btnCalcAbs_clicked();

  void on_btnSampDel_clicked();

  void on_btnSampAdd_clicked();

  void on_cbbCalibType_currentIndexChanged(int index);

 private:
  Ui::CalibPageWgt *ui;

  QStandardItemModel *m_calibModel;
  QStandardItemModel *m_verifyModel;
  QStandardItemModel *m_sampleModel;

  struct ItemWgt {
    QString m_name;
    ItemEditWgt *m_toolWgt;
    ItemGraphWgt *m_graphWgt;
  };
  QMap<ItemPo::ItemType, ItemWgt> m_itemWgtMap;
  QMap<quint8, QString> m_sampleItems;
};

#endif  // CALIBPAGEWGT_H
