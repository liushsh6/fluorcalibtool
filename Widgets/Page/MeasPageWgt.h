#ifndef MEASPAGEWGT_H
#define MEASPAGEWGT_H

#include <QChartGlobal>
#include <QWidget>

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class MeasPageWgt;
}

class MeasPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit MeasPageWgt(QWidget *parent = nullptr);
  ~MeasPageWgt();

 private:
  Ui::MeasPageWgt *ui;
};

#endif  // MEASPAGEWGT_H
