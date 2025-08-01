#include "CurveChartView.h"

#include <QLineSeries>
#include <QScatterSeries>
#include <QValueAxis>

#include "Algorithm/Fitting/AlgoAgent.h"
#include "Database/Po/FittingPo.h"
#include "ui_CurveChartView.h"

CurveChartView::CurveChartView(QWidget *parent)
    : QWidget(parent), ui(new Ui::CurveChartView) {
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

CurveChartView::~CurveChartView() { delete ui; }

void CurveChartView::setFitting(FittingPtr ptr) {
  auto chart = ui->chartView->chart();
  auto axisX = chart->axes(Qt::Horizontal).first();
  auto axisY = chart->axes(Qt::Vertical).first();
  chart->removeAllSeries();

  if (ptr == nullptr) return;

  auto fitModel = calib::create(ptr->m_calibMethon);
  if (!fitModel->deserialise(ptr->m_calibPara)) {
    return;
  }

  std::vector<double> slobVect, reacVect;
  ptr->getCalibData(slobVect, reacVect);
  double xMinValue;
  double xMaxValue;
  double yMinValue;
  double yMaxValue;
  xMinValue = *std::min_element(slobVect.begin(), slobVect.end());
  xMaxValue = *std::max_element(slobVect.begin(), slobVect.end());
  yMinValue = *std::min_element(reacVect.begin(), reacVect.end());
  yMaxValue = *std::max_element(reacVect.begin(), reacVect.end());

  uint pointCount = 50;

  // 重新计算y轴范围
  const double &upperY = yMaxValue;
  const double &lowerY = yMinValue;
  double intervalY = (upperY - lowerY) / pointCount;
  axisY->setRange(lowerY - 5 * intervalY, upperY + 5 * intervalY);

  // 重新计算x轴范围
  const double &upperX = xMaxValue;
  const double &lowerX = xMinValue;
  double intervalX = (upperX - lowerX) / pointCount;
  axisX->setRange(lowerX - 2 * intervalX, upperX + 2 * intervalX);

  QLineSeries *series = new QLineSeries(chart);
  for (uint i = 0; i <= pointCount; i++) {
    double x = lowerX + i * intervalX;
    double y = fitModel->predict(x);
    series->append(x, y);
  }
  chart->addSeries(series);
  series->attachAxis(axisX);
  series->attachAxis(axisY);

  QScatterSeries *series2 = new QScatterSeries(chart);
  for (int i = 0; i < slobVect.size(); i++) {
    series2->append(slobVect.at(i), reacVect.at(i));
    // LOG_DEBUG << x1Value.at(i) << y1Value.at(i);
  }
  chart->addSeries(series2);
  series2->attachAxis(axisX);
  series2->attachAxis(axisY);
}

void CurveChartView::clearAll() {
  auto chart = ui->chartView->chart();
  chart->removeAllSeries();
}
