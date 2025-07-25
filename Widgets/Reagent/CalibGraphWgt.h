#ifndef CALIBGRAPHWGT_H
#define CALIBGRAPHWGT_H

#include <QChartGlobal>
#include <QWidget>

#include "Database/Po/SubItemPo.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class CalibGraphWgt;
}

class CalibGraphWgt : public QWidget {
  Q_OBJECT

 public:
  explicit CalibGraphWgt(QWidget *parent = nullptr);
  ~CalibGraphWgt();

 private:
  Ui::CalibGraphWgt *ui;
};

#endif  // CALIBGRAPHWGT_H
