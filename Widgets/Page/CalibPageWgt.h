#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QChartView>
#include <QStandardItemModel>
#include <QTableView>
#include <QTcpSocket>
#include <QWidget>

#include "Database/Po/FittingPo.h"
#include "Database/Po/SubItemPo.h"
#include "NetWork/Frame/InstrDef.h"
#include "Widgets/Reagent/CalibGraphWgt.h"
#include "Widgets/Reagent/IPage.h"
#include "Widgets/Reagent/ItemEditWgt.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE
namespace Ui {
class CalibPageWgt;
}

class CalibPageWgt : public QWidget, public IPage {
  Q_OBJECT

 public:
  explicit CalibPageWgt(QWidget *parent = nullptr);
  ~CalibPageWgt();

 private:
  Ui::CalibPageWgt *ui;
};

#endif  // CALIBPAGEWGT_H
