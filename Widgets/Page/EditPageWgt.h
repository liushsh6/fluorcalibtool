#ifndef EDITPAGEWGT_H
#define EDITPAGEWGT_H

#include <QAbstractSocket>
#include <QButtonGroup>
#include <QChartGlobal>
#include <QGraphicsScene>
#include <QMap>
#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/PeakPo.h"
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

 private:
  Ui::EditPageWgt *ui;
};

#endif  // EDITPAGEWGT_H
