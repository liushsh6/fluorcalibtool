#include "ItemGraphWgt.h"

#include <QLineSeries>
#include <QScatterSeries>
#include <QValueAxis>

#include "Database/Po/CalibDataPo.h"
#include "Public/CalAlgo/Detail/CalDetail.h"
#include "Public/CalAlgo/Srv/CalAlgoAgent.h"
#include "QrCode/CalibrateParam.h"
#include "ui_ItemGraphWgt.h"

ItemGraphWgt::ItemGraphWgt(QString title, QWidget *parent)
    : QWidget(parent), ui(new Ui::ItemGraphWgt) {
  ui->setupUi(this);

  ui->chartView->setRenderHint(QPainter::Antialiasing);

  QChart *chart = new QChart();
  chart->setTitle(title);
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

ItemGraphWgt::~ItemGraphWgt() { delete ui; }

void ItemGraphWgt::setItemPtr(ItemPtr itemPtr) {
  m_itemPtr = itemPtr;
#if 0
  m_paramsVect = CalibrateParam::cvtBytes2Param(m_itemPtr->m_calParam);

  std::vector<std::pair<double, double> > points;
  for (int i = 0; i < m_itemPtr->m_calibDataPtrVect.size(); i++) {
    auto calibPtr = m_itemPtr->m_calibDataPtrVect.at(i);
    points.push_back({calibPtr->m_reaction, calibPtr->m_density});
  }
  this->setText(itemPtr->m_calibMethon, m_paramsVect);
  this->setGraph(itemPtr->m_calibMethon, points, m_paramsVect);
#endif
}

void ItemGraphWgt::saveItem() {
#if 0
  m_itemPtr->m_calParam = CalibrateParam::cvtParam2Bytes(m_paramsVect);
  // LOG_DEBUG << m_paramsVect << m_itemPtr->m_calParam.toHex();
#endif
}

void ItemGraphWgt::setText(ECalibrateMethod method,
                           std::vector<double> paramVect) {
  auto text = calParaStr(paramVect, CalDetail::paramNameVect(method));
  ui->lblParamsShow->setText(text);
}

QString ItemGraphWgt::calParaStr(const std::vector<double> &paraVect,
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

void ItemGraphWgt::setGraph(ECalibrateMethod method,
                            std::vector<std::pair<double, double> > points,
                            std::vector<double> paramVect) {
  m_paramsVect.assign(paramVect.begin(), paramVect.end());
  // return;

  // LOG_DEBUG << (int)method;
  // LOG_DEBUG << points.size() << paramVect.size();
  if (0) {
    LOG_INFO << points.at(0).first << points.at(0).second;
    LOG_INFO << points.at(1).first << points.at(1).second;
    LOG_INFO << points.at(2).first << points.at(2).second;
    LOG_INFO << points.at(3).first << points.at(3).second;
    LOG_INFO << points.at(4).first << points.at(4).second;

    LOG_DEBUG << paramVect.at(0) << paramVect.at(1) << paramVect.at(2)
              << paramVect.at(3) << paramVect.at(4);
  }

  QVector<double> x1Value, y1Value;
  for (auto p : points) {
    x1Value.push_back(p.second);
    y1Value.push_back(p.first);
  }

  /** RCPair: <反应度，浓度> **/
  // std::vector<ICalAlgo::RCPair> rcVect;
  // for (std::size_t rcIndex = 0;
  //      (rcIndex < x1Value.size() && rcIndex < y1Value.size()); ++rcIndex) {
  //   rcVect.emplace_back(
  //       std::make_pair(y1Value.at(rcIndex), x1Value.at(rcIndex)));
  // }

  double xMinValue;
  double xMaxValue;
  double yMinValue;
  double yMaxValue;
  xMinValue = *std::min_element(x1Value.begin(), x1Value.end());
  xMaxValue = *std::max_element(x1Value.begin(), x1Value.end());
  yMinValue = *std::min_element(y1Value.begin(), y1Value.end());
  yMaxValue = *std::max_element(y1Value.begin(), y1Value.end());

  auto calPtr = CalAlgoAgent::instance().create(method);
  if (!calPtr->init(paramVect)) {
    LOG_INFO << "no algorithm!";
    return;
  }

  auto chart = ui->chartView->chart();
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

  chart->removeAllSeries();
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
  for (int i = 0; i < x1Value.size(); i++) {
    series2->append(x1Value.at(i), y1Value.at(i));
    // LOG_DEBUG << x1Value.at(i) << y1Value.at(i);
  }
  chart->addSeries(series2);
  series2->attachAxis(axisX);
  series2->attachAxis(axisY);
}
