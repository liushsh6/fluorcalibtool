#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QWidget>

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

 private slots:
  void on_btnStartMeasure_clicked();

  void on_pushButton_clicked();

 private:
  Ui::CalibPageWgt *ui;
};

#endif  // CALIBPAGEWGT_H
