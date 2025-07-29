#ifndef MEASPAGEWGT_H
#define MEASPAGEWGT_H

#include <QChartGlobal>
#include <QWidget>

#include "Widgets/Widget/IPageWidget.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class MeasPageWgt;
}

class MeasPageWgt : public IPageWidget {
  Q_OBJECT

 public:
  explicit MeasPageWgt(QWidget *parent = nullptr);
  ~MeasPageWgt();

  void onEnter(EPageModel) override;

 private slots:
  void on_btnMeasure_clicked();

 private:
  void initUi();

 private:
  Ui::MeasPageWgt *ui;
};

#endif  // MEASPAGEWGT_H
