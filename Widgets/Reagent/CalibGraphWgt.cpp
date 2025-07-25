#include "CalibGraphWgt.h"

#include <QLineSeries>
#include <QScatterSeries>
#include <QValueAxis>

#include "ui_CalibGraphWgt.h"

CalibGraphWgt::CalibGraphWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::CalibGraphWgt) {
  ui->setupUi(this);

  ui->chartView->setRenderHint(QPainter::Antialiasing);

  QChart *chart = new QChart();
  chart->legend()->hide();

  // 添加坐标轴
  auto axisX = new QValueAxis();
  auto axisY = new QValueAxis();
  axisX->setTitleText(tr("浓度(X)"));
  axisY->setTitleText(tr("反应度(Y)"));
  chart->addAxis(axisX, Qt::AlignBottom);
  chart->addAxis(axisY, Qt::AlignLeft);

  axisX->setRange(0, 10);
  axisY->setRange(0, 10);
  axisX->setTickCount(9);
  axisY->setTickCount(9);

  ui->chartView->setChart(chart);
}

CalibGraphWgt::~CalibGraphWgt() { delete ui; }
