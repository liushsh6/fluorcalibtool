#include "CalibGraphWgt.h"

#include <QLineSeries>
#include <QScatterSeries>
#include <QValueAxis>

#include "Database/Po/CalibDataPo.h"
#include "Public/CalAlgo/Detail/CalDetail.h"
#include "Public/CalAlgo/Srv/CalAlgoAgent.h"
#include "QrCode/CalibrateParam.h"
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
  axisX->setTitleText(tr("溶度(X)"));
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

void CalibGraphWgt::setTitle(QString title) {
  ui->chartView->chart()->setTitle(title);
}

void CalibGraphWgt::setSampPtr(SampPtr sampPtr) {
  m_sampPtr = sampPtr;

  setTitle(enumToUiString(sampPtr->m_sampTypePtr->m_sampType));

  m_paramsVect = CalibrateParam::cvtBytes2Param(sampPtr->m_calParam);
  this->setText(m_sampPtr->m_calibMethon, m_paramsVect);

  QVector<double> slobVect, reacVect;
  sampPtr->getCalibData(slobVect, reacVect);
  this->setGraph(m_sampPtr->m_calibMethon, slobVect, reacVect, m_paramsVect);
}

void CalibGraphWgt::saveSamp() {
  m_sampPtr->m_calParam = CalibrateParam::cvtParam2Bytes(m_paramsVect);
}

void CalibGraphWgt::setText(ECalibrateMethod method,
                           std::vector<double> paramVect) {
  auto text = calParaStr(paramVect, CalDetail::paramNameVect(method));
  ui->lblParamsShow->setText(text);
}

QString CalibGraphWgt::calParaStr(const std::vector<double> &paraVect,
                                 const std::vector<QString> &paramNameVect) {
  QStringList paramList;
  for (std::size_t index = 0;
       (index < paraVect.size() && index < paramNameVect.size()); ++index) {
    double value = paraVect.at(index);
    QString name = paramNameVect.at(index);
    paramList.append(QString("%1:%2").arg(name).arg(value));
  }
  return paramList.join(", ");
}

void CalibGraphWgt::setGraph(ECalibrateMethod method, QVector<double> slobVect,
                            QVector<double> reacVect,
                            std::vector<double> paramVect) {
  m_paramsVect.assign(paramVect.begin(), paramVect.end());

  double xMinValue;
  double xMaxValue;
  double yMinValue;
  double yMaxValue;
  xMinValue = *std::min_element(slobVect.begin(), slobVect.end());
  xMaxValue = *std::max_element(slobVect.begin(), slobVect.end());
  yMinValue = *std::min_element(reacVect.begin(), reacVect.end());
  yMaxValue = *std::max_element(reacVect.begin(), reacVect.end());

  auto chart = ui->chartView->chart();
  chart->removeAllSeries();

  auto calPtr = CalAlgoAgent::instance().create(method);
  if (!calPtr->init(paramVect)) {
    LOG_INFO << "no algorithm!";
    return;
  }

  auto axisX = chart->axes(Qt::Horizontal).first();
  auto axisY = chart->axes(Qt::Vertical).first();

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
  for (int i = 0; i <= pointCount; i++) {
    double y = 0.0f;
    double x = lowerX + i * intervalX;
    if (calPtr->calcR(x, y)) {
      series->append(x, y);
      // LOG_INFO << i << x << y;
    }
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
