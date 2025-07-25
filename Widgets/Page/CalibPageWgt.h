#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QChartView>
#include <QStandardItemModel>
#include <QTableView>
#include <QTcpSocket>
#include <QWidget>

#include "Database/Po/SubItemPo.h"
#include "Database/Po/FittingPo.h"
#include "NetWork/Frame/InstrDef.h"
#include "Widgets/Reagent/CalibGraphWgt.h"
#include "Widgets/Reagent/ItemEditWgt.h"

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
  Ui::CalibPageWgt *ui;
};

#endif  // CALIBPAGEWGT_H
