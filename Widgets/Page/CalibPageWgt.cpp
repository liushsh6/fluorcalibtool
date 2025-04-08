#include "CalibPageWgt.h"

#include "Common/GlobalData.h"
#include "Common/GlobalEnum.h"
#include "Database/Po/CalibDataPo.h"
#include "Database/Po/ItemPo.h"
#include "Database/Po/RangePo.h"
#include "MVD/Delegate/DoubleSpinBoxDelegate.h"
#include "MVD/Delegate/SpinBoxDelegate.h"
#include "NetWork/Protocol/CalibMeas.h"
#include "Public/CalAlgo/Abs/ICalAlgo.h"
#include "Public/CalAlgo/Detail/CalDetail.h"
#include "Public/CalAlgo/Srv/CalAlgoAgent.h"
#include "Public/NetWork/TcpSocket.h"
#include "Public/QrCode/CalibrateParam.h"
#include "magic_enum.hpp"
#include "ui_CalibPageWgt.h"

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);

  ui->splitter->setSizes({250, 1000});

  m_itemWidgetMap = {
      {ItemPo::IT_T1,
       {ui->toolBox->itemText(0), QIcon(), ui->toolBox->widget(0),
        ui->tabWidget->widget(0), ui->chartViewT1}},
      {ItemPo::IT_T2,
       {ui->toolBox->itemText(1), QIcon(), ui->toolBox->widget(1),
        ui->tabWidget->widget(1), ui->chartViewT2}},
      {ItemPo::IT_T3,
       {ui->toolBox->itemText(2), QIcon(), ui->toolBox->widget(2),
        ui->tabWidget->widget(2), ui->chartViewT3}}};

  this->createChart();
  this->createSocket();
  this->createDataGui();
}

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::showEvent(QShowEvent *e) {
  auto igPtr = GlobalData::instance().getItemGroup();
  if (igPtr->m_itemPtrVect.size() == 0) {
    LOG_FATA << "not have item data.";
    return;
  }

  if (igPtr->m_itemPtrVect.first()->m_rangePtrVect.size() == 0) {
    qx::dao::fetch_by_id_with_all_relation(igPtr->m_itemPtrVect);
  }

  auto cbbIdx = ui->cbbCalibType->findData((char)igPtr->m_calibMethon);
  ui->cbbCalibType->setCurrentIndex(cbbIdx);
  ui->cbbVerifyItemSel->setCurrentIndex(0);

  qApp->processEvents();

  for (int row = 0; row < m_calibModel->rowCount(); ++row) {
    for (int col = 0; col < m_calibModel->columnCount(); ++col) {
      m_calibModel->item(row, col)->setEditable(false);
    }
  }

  if (igPtr->m_itemPtrVect.first()->m_calibDataPtrVect.size() != 0) {
    for (int i = 0; i < igPtr->m_itemPtrVect.size(); i++) {
      auto col = int(igPtr->m_itemPtrVect.at(i)->m_itemType) * 2;
      for (int j = 0; j < m_calibModel->rowCount(); j++) {
        auto &calibDataPtrVect = igPtr->m_itemPtrVect.at(i)->m_calibDataPtrVect;

        m_calibModel->item(j, col)->setEditable(true);
        m_calibModel->item(j, col + 1)->setEditable(true);

        if (j >= calibDataPtrVect.size()) continue;

        m_calibModel->setData(m_calibModel->index(j, col),
                              calibDataPtrVect.at(j)->m_reaction);
        m_calibModel->setData(m_calibModel->index(j, col + 1),
                              calibDataPtrVect.at(j)->m_density);
      }
    }
  } else {
    for (int i = 0; i < igPtr->m_itemPtrVect.size(); i++) {
      if (!igPtr->m_itemPtrVect.at(i)->m_isDelete) {
        auto col = int(igPtr->m_itemPtrVect.at(i)->m_itemType) * 2;

        for (int row = 0; row < m_calibModel->rowCount(); ++row) {
          m_calibModel->item(row, col)->setEditable(true);
          m_calibModel->item(row, col + 1)->setEditable(true);
        }
      }
    }
  }

  auto chart = ui->chartView->chart();
  auto axisX = chart->axes(Qt::Horizontal).first();
  axisX->setRange(0, igPtr->m_collectingPoints);

  while (ui->toolBox->count() > 1) {
    ui->toolBox->removeItem(1);
    ui->tabWidget->removeTab(1);
    ui->cbbVerifyItemSel->removeItem(1);
  }

  for (auto itemPtr : igPtr->m_itemPtrVect) {
    if (itemPtr->m_itemType != ItemPo::IT_T1 && !itemPtr->m_isDelete) {
      //[1]
      const auto &wgtSet = m_itemWidgetMap.value(itemPtr->m_itemType);
      ui->tabWidget->insertTab(itemPtr->m_itemType, wgtSet.m_tabWidget,
                               wgtSet.m_icon, wgtSet.m_name);
      ui->toolBox->addItem(wgtSet.m_toolBox, wgtSet.m_icon, wgtSet.m_name);
      ui->cbbVerifyItemSel->addItem(wgtSet.m_icon, wgtSet.m_name);
      // LOG_DEBUG << wgtSet.m_name;
    }
    //[2]
    setItemEditData(itemPtr);
  }

  QWidget::showEvent(e);
}

void CalibPageWgt::hideEvent(QHideEvent *e) {
  updateViewToModel();
  QWidget::hideEvent(e);
}

void CalibPageWgt::createChart() {
  ui->chartViewT1->setRenderHint(QPainter::Antialiasing);
  ui->chartViewT2->setRenderHint(QPainter::Antialiasing);
  ui->chartViewT3->setRenderHint(QPainter::Antialiasing);

  //[0]
  QChart *chart = new QChart();
  chart->legend()->hide();
  chart->setTitle(QString::fromLocal8Bit("原始数据"));

  // 添加坐标轴
  auto axisX = new QValueAxis();
  auto axisY = new QValueAxis();
  axisX->setTitleText("No.");
  axisY->setTitleText("Ad");
  chart->addAxis(axisX, Qt::AlignBottom);
  chart->addAxis(axisY, Qt::AlignLeft);

  axisX->setRange(0, 600);
  axisY->setRange(0, 65535);
  axisX->setTickCount(9);
  axisY->setTickCount(9);

  ui->chartView->setChart(chart);

  //[1]
  for (const auto &key : m_itemWidgetMap.keys()) {
    QChart *chart = new QChart();
    chart->legend()->hide();
    chart->setTitle(QString::fromLocal8Bit("原始数据"));

    // 添加坐标轴
    auto axisX = new QValueAxis();
    auto axisY = new QValueAxis();
    axisX->setTitleText(QString::fromLocal8Bit("溶度(X)"));
    axisY->setTitleText(QString::fromLocal8Bit("反应度(Y)"));
    chart->addAxis(axisX, Qt::AlignBottom);
    chart->addAxis(axisY, Qt::AlignLeft);

    axisX->setRange(0, 10);
    axisY->setRange(0, 10);
    axisX->setTickCount(9);
    axisY->setTickCount(9);

    m_itemWidgetMap.value(key).m_chartView->setChart(chart);
  }
}

void CalibPageWgt::createSocket() {
  ui->lblNetSta->setStyleSheet("background-color:red");
  connect(&TcpSocket::instance(), &TcpSocket::stateChanged, this,
          &CalibPageWgt::stateChanged);
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &CalibPageWgt::frameReady);
}

void CalibPageWgt::createDataGui() {
  ui->cbbCalcT1->addItem("C", ItemPo::CT_C);

  ui->cbbCalcT1->addItem("T1", ItemPo::CT_T1);
  ui->cbbCalcT1->addItem("C/T1", ItemPo::CT_C_T1);
  ui->cbbCalcT1->addItem("T1/C", ItemPo::CT_T1_C);

  ui->cbbCalcT1->addItem("T2", ItemPo::CT_T2);
  ui->cbbCalcT1->addItem("C/T2", ItemPo::CT_C_T2);
  ui->cbbCalcT1->addItem("T2/C", ItemPo::CT_T2_C);
  ui->cbbCalcT1->addItem("T1/T2", ItemPo::CT_T1_T2);
  ui->cbbCalcT1->addItem("T2/T1", ItemPo::CT_T2_T1);

  ui->cbbCalcT1->addItem("T3", ItemPo::CT_T3);
  ui->cbbCalcT1->addItem("C/T3", ItemPo::CT_C_T3);
  ui->cbbCalcT1->addItem("T3/C", ItemPo::CT_T3_C);
  ui->cbbCalcT1->addItem("T1/T3", ItemPo::CT_T1_T3);
  ui->cbbCalcT1->addItem("T3/T1", ItemPo::CT_T3_T1);
  ui->cbbCalcT1->addItem("T2/T3", ItemPo::CT_T2_T3);
  ui->cbbCalcT1->addItem("T3/T2", ItemPo::CT_T3_T2);

  // [1]
  m_rangeModelT1 = new QStandardItemModel(6, 3, this);
  m_rangeModelT2 = new QStandardItemModel(6, 3, this);
  m_rangeModelT3 = new QStandardItemModel(6, 3, this);

  ui->tableVRangeT1->setModel(m_rangeModelT1);
  ui->tableVRangeT2->setModel(m_rangeModelT2);
  ui->tableVRangeT3->setModel(m_rangeModelT3);

  for (auto *view : {ui->tableVRangeT1, ui->tableVRangeT2, ui->tableVRangeT3}) {
    view->setItemDelegateForColumn(0, new DoubleSpinBoxDelegate());
    view->setItemDelegateForColumn(1, new DoubleSpinBoxDelegate());
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  }

  for (auto *model : {m_rangeModelT1, m_rangeModelT2, m_rangeModelT3}) {
    model->setHeaderData(0, Qt::Horizontal, QString::fromLocal8Bit("最小值"));
    model->setHeaderData(1, Qt::Horizontal, QString::fromLocal8Bit("最大值"));
    model->setHeaderData(2, Qt::Horizontal, QString::fromLocal8Bit("标签"));
  }

  m_calibModel = new QStandardItemModel(0, 6, this);
  m_calibModel->setHeaderData(0, Qt::Horizontal,
                              QString::fromLocal8Bit("T1反应度"));
  m_calibModel->setHeaderData(1, Qt::Horizontal,
                              QString::fromLocal8Bit("T1溶度"));
  m_calibModel->setHeaderData(2, Qt::Horizontal,
                              QString::fromLocal8Bit("T2反应度"));
  m_calibModel->setHeaderData(3, Qt::Horizontal,
                              QString::fromLocal8Bit("T2溶度"));
  m_calibModel->setHeaderData(4, Qt::Horizontal,
                              QString::fromLocal8Bit("T3反应度"));
  m_calibModel->setHeaderData(5, Qt::Horizontal,
                              QString::fromLocal8Bit("T3溶度"));
  ui->tableViewCalib->setItemDelegateForColumn(0, new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setItemDelegateForColumn(1, new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setItemDelegateForColumn(2, new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setItemDelegateForColumn(3, new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setItemDelegateForColumn(4, new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setItemDelegateForColumn(5, new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setModel(m_calibModel);
  ui->tableViewCalib->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  m_verifyModel = new QStandardItemModel(5, 2, this);
  m_verifyModel->setHeaderData(0, Qt::Horizontal,
                               QString::fromLocal8Bit("反应度"));
  m_verifyModel->setHeaderData(1, Qt::Horizontal,
                               QString::fromLocal8Bit("溶度"));
  ui->tableViewVerify->setItemDelegateForColumn(0,
                                                new DoubleSpinBoxDelegate(2));
  ui->tableViewVerify->setItemDelegateForColumn(1,
                                                new DoubleSpinBoxDelegate(2));
  ui->tableViewVerify->setModel(m_verifyModel);
  ui->tableViewVerify->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  // [2]
  ui->cbbCalibType->addItem(
      QString::fromLocal8Bit("1点线性法"),
      static_cast<char>(ECalibrateMethod::OnePointLinear));
  ui->cbbCalibType->addItem(
      QString::fromLocal8Bit("2点线性法"),
      static_cast<char>(ECalibrateMethod::TwoPointLinear));
  ui->cbbCalibType->addItem(
      QString::fromLocal8Bit("5点非线性逻辑法"),
      static_cast<char>(ECalibrateMethod::FivePointLogic));
  ui->cbbCalibType->addItem(
      QString::fromLocal8Bit("4点非线性逻辑法"),
      static_cast<char>(ECalibrateMethod::FourPointLogic));
  ui->cbbCalibType->addItem(QString::fromLocal8Bit("5点非线性指数法"),
                            static_cast<char>(ECalibrateMethod::FivePointExp));
  ui->cbbCalibType->addItem(QString::fromLocal8Bit("5点非线性多项式法"),
                            static_cast<char>(ECalibrateMethod::FivePointPoly));
}

void CalibPageWgt::setItemEditData(const ItemPtr itemPtr) {
  switch (itemPtr->m_itemType) {
    case ItemPo::IT_T1: {
      ui->letNameT1->setText(itemPtr->m_name);
      ui->letUnitT1->setText(itemPtr->m_unit);
      ui->cbbDecimalT1->setCurrentIndex(itemPtr->m_decimal);
      ui->cbbCalcT1->setCurrentIndex(itemPtr->m_calcType);
      ui->dsbxLineMinT1->setValue(itemPtr->m_lineMin);
      ui->dsbxLineMaxT1->setValue(itemPtr->m_lineMax);

      int i = 0;
      for (const auto &rangePo : itemPtr->m_rangePtrVect) {
        ui->tableVRangeT1->setRowHidden(i, rangePo->m_isDelete);
        m_rangeModelT1->setData(m_rangeModelT1->index(i, 0),
                                rangePo->m_minValue);
        m_rangeModelT1->setData(m_rangeModelT1->index(i, 1),
                                rangePo->m_maxValue);
        m_rangeModelT1->setData(m_rangeModelT1->index(i, 2), rangePo->m_label);
        i++;
      }

    } break;
    case ItemPo::IT_T2: {
      ui->letNameT2->setText(itemPtr->m_name);
      ui->letUnitT2->setText(itemPtr->m_unit);
      ui->cbbDecimalT2->setCurrentIndex(itemPtr->m_decimal);
      ui->cbbCalcT2->setCurrentIndex(itemPtr->m_calcType);
      ui->dsbxLineMinT2->setValue(itemPtr->m_lineMin);
      ui->dsbxLineMaxT2->setValue(itemPtr->m_lineMax);

      int i = 0;
      for (const auto &rangePo : itemPtr->m_rangePtrVect) {
        ui->tableVRangeT2->setRowHidden(i, rangePo->m_isDelete);
        m_rangeModelT2->setData(m_rangeModelT2->index(i, 0),
                                rangePo->m_minValue);
        m_rangeModelT2->setData(m_rangeModelT2->index(i, 1),
                                rangePo->m_maxValue);
        m_rangeModelT2->setData(m_rangeModelT2->index(i, 2), rangePo->m_label);
        i++;
      }
    } break;
    case ItemPo::IT_T3: {
      ui->letNameT3->setText(itemPtr->m_name);
      ui->letUnitT3->setText(itemPtr->m_unit);
      ui->cbbDecimalT3->setCurrentIndex(itemPtr->m_decimal);
      ui->cbbCalcT3->setCurrentIndex(itemPtr->m_calcType);
      ui->dsbxLineMinT3->setValue(itemPtr->m_lineMin);
      ui->dsbxLineMaxT3->setValue(itemPtr->m_lineMax);

      int i = 0;
      for (const auto &rangePo : itemPtr->m_rangePtrVect) {
        ui->tableVRangeT3->setRowHidden(i, rangePo->m_isDelete);
        m_rangeModelT3->setData(m_rangeModelT3->index(i, 0),
                                rangePo->m_minValue);
        m_rangeModelT3->setData(m_rangeModelT3->index(i, 1),
                                rangePo->m_maxValue);
        m_rangeModelT3->setData(m_rangeModelT3->index(i, 2), rangePo->m_label);
        i++;
      }
    } break;
    default:
      break;
  }
}

void CalibPageWgt::setRangeAdd(QTableView *view, QStandardItemModel *model) {
  for (int i = 0; i < model->rowCount(); i++) {
    if (view->isRowHidden(i)) {
      view->setRowHidden(i, false);
      break;
    }
  }
}

void CalibPageWgt::setRangeSub(QTableView *view) {
  for (int i = 5; i > 0; i--) {
    if (!view->isRowHidden(i)) {
      view->setRowHidden(i, true);
      break;
    }
  }
}

void CalibPageWgt::updateGraphics(const ItemPtr itemPtr) {
  QVector<double> x1Value, y1Value;
  for (auto calibDataPtr : itemPtr->m_calibDataPtrVect) {
    x1Value.push_back(calibDataPtr->m_density);
    y1Value.push_back(calibDataPtr->m_reaction);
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

  auto calPtr = CalAlgoAgent::instance().create(
      (ECalibrateMethod)ui->cbbCalibType->currentData().toInt());
  auto paramVect = CalibrateParam::cvtBytes2Param(itemPtr->m_calParam);
  if (!calPtr->init(paramVect)) {
    LOG_INFO << "no algorithm!";
    return;
  }

  auto chart = m_itemWidgetMap[itemPtr->m_itemType].m_chartView->chart();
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

  chart->series().clear();
  QLineSeries *series = new QLineSeries(chart);
  for (int i = 0; i <= pointCount; i++) {
    double y = 0.0f;
    double x = lowerX + i * intervalX;
    if (calPtr->calcR(x, y)) {
      series->append(x, y);
    }
    LOG_DEBUG << x << y;
  }
  chart->addSeries(series);
  series->attachAxis(axisX);
  series->attachAxis(axisY);

  QScatterSeries *series2 = new QScatterSeries(chart);
  for (int i = 0; i < x1Value.size(); i++) {
    series2->append(x1Value.at(i), y1Value.at(i));
  }
  chart->addSeries(series2);
  series2->attachAxis(axisX);
  series2->attachAxis(axisY);
}

void CalibPageWgt::updateViewToModel() {
  auto igPtr = GlobalData::instance().getItemGroup();
  igPtr->m_calibMethon =
      (ECalibrateMethod)ui->cbbCalibType->currentData().value<char>();
  for (auto itemPtr : igPtr->m_itemPtrVect) {
    if (itemPtr->m_isDelete) continue;

    //[1]
    switch (itemPtr->m_itemType) {
      case ItemPo::IT_T1: {
        itemPtr->m_name = ui->letNameT1->text();
        itemPtr->m_unit = ui->letUnitT1->text();
        itemPtr->m_decimal = ui->cbbDecimalT1->currentIndex();
        itemPtr->m_calcType =
            (ItemPo::CalculateType)ui->cbbCalcT1->currentData().value<int>();
        itemPtr->m_lineMin = ui->dsbxLineMinT1->value();
        itemPtr->m_lineMax = ui->dsbxLineMaxT1->value();

        for (int i = 0; i < itemPtr->m_rangePtrVect.size(); i++) {
          auto rangePtr = itemPtr->m_rangePtrVect.at(i);
          rangePtr->m_minValue =
              m_rangeModelT1->data(m_rangeModelT1->index(i, 0)).toDouble();
          rangePtr->m_maxValue =
              m_rangeModelT1->data(m_rangeModelT1->index(i, 1)).toDouble();
          rangePtr->m_label =
              m_rangeModelT1->data(m_rangeModelT1->index(i, 2)).toString();
          rangePtr->m_isDelete = ui->tableVRangeT1->isRowHidden(i);
        }

      } break;
      case ItemPo::IT_T2: {
        itemPtr->m_name = ui->letNameT2->text();
        itemPtr->m_unit = ui->letUnitT2->text();
        itemPtr->m_decimal = ui->cbbDecimalT2->currentIndex();
        itemPtr->m_calcType =
            (ItemPo::CalculateType)ui->cbbCalcT2->currentData().value<int>();
        itemPtr->m_lineMin = ui->dsbxLineMinT2->value();
        itemPtr->m_lineMax = ui->dsbxLineMaxT2->value();

        for (int i = 0; i < itemPtr->m_rangePtrVect.size(); i++) {
          auto rangePtr = itemPtr->m_rangePtrVect.at(i);
          rangePtr->m_minValue =
              m_rangeModelT2->data(m_rangeModelT2->index(i, 0)).toDouble();
          rangePtr->m_maxValue =
              m_rangeModelT2->data(m_rangeModelT2->index(i, 1)).toDouble();
          rangePtr->m_label =
              m_rangeModelT2->data(m_rangeModelT2->index(i, 2)).toString();
          rangePtr->m_isDelete = ui->tableVRangeT2->isRowHidden(i);
        }
      } break;
      case ItemPo::IT_T3: {
        itemPtr->m_name = ui->letNameT3->text();
        itemPtr->m_unit = ui->letUnitT3->text();
        itemPtr->m_decimal = ui->cbbDecimalT3->currentIndex();
        itemPtr->m_calcType =
            (ItemPo::CalculateType)ui->cbbCalcT3->currentData().value<int>();
        itemPtr->m_lineMin = ui->dsbxLineMinT3->value();
        itemPtr->m_lineMax = ui->dsbxLineMaxT3->value();

        for (int i = 0; i < itemPtr->m_rangePtrVect.size(); i++) {
          auto rangePtr = itemPtr->m_rangePtrVect.at(i);
          rangePtr->m_minValue =
              m_rangeModelT3->data(m_rangeModelT3->index(i, 0)).toDouble();
          rangePtr->m_maxValue =
              m_rangeModelT3->data(m_rangeModelT3->index(i, 1)).toDouble();
          rangePtr->m_label =
              m_rangeModelT3->data(m_rangeModelT3->index(i, 2)).toString();
          rangePtr->m_isDelete = ui->tableVRangeT3->isRowHidden(i);
        }
      } break;
      default:
        break;
    }

    //[2]
    itemPtr->m_calibDataPtrVect.clear();
    auto col = itemPtr->m_itemType * 2;
    for (int i = 0; i < m_calibModel->rowCount(); i++) {
      CalibDataPtr calibPtr(new CalibDataPo);
      calibPtr->m_reaction =
          m_calibModel->data(m_calibModel->index(i, col)).toDouble();
      calibPtr->m_density =
          m_calibModel->data(m_calibModel->index(i, col + 1)).toDouble();
      calibPtr->m_itemPtr = itemPtr;

      itemPtr->m_calibDataPtrVect << calibPtr;
    }
  }
}

QString CalibPageWgt::calParaStr(const std::vector<double> &paraVect,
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

void CalibPageWgt::on_btnStartMeasure_clicked() {}

void CalibPageWgt::on_pushButton_clicked() {
  CalibMeasRqs rqs;
  rqs.m_calibType = ECalibrateMethod::FivePointLogic;
  rqs.m_solbVect = {1.1, 1.2, 1.3, 1.4, 1.5, 0.9, -11, -8.9, 98.2};
  TcpSocket::instance().sendFrame(Instruction::CalibrationMeasure,
                                  rqs.toJson());
}

void CalibPageWgt::stateChanged(QAbstractSocket::SocketState sta) {
  if (QAbstractSocket::ConnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:green");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器已连接"));
  } else if (QAbstractSocket::UnconnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:red");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器未连接"));
  }
}

void CalibPageWgt::frameReady(Instruction instruction, QByteArray buf) {
  // ok
}

void CalibPageWgt::on_cbbCalibType_currentIndexChanged(int index) {
  auto calibType =
      (ECalibrateMethod)ui->cbbCalibType->itemData(index).value<char>();

  m_calibModel->removeRows(0, m_calibModel->rowCount());

  if (calibType == ECalibrateMethod::OnePointLinear) {
    QList<QStandardItem *> colItemList;
    for (int i = 0; i < 6; i++) {
      QStandardItem *item = new QStandardItem;
      item->setData(0, Qt::EditRole);
      colItemList << item;
    }
    m_calibModel->appendRow(colItemList);
    ui->btnAddRow->setEnabled(false);
    ui->btnDelRow->setEnabled(false);
  }

  else if (calibType == ECalibrateMethod::TwoPointLinear) {
    for (int j = 0; j < 2; j++) {
      QList<QStandardItem *> colItemList;
      for (int i = 0; i < 6; i++) {
        QStandardItem *item = new QStandardItem;
        item->setData(0, Qt::EditRole);
        colItemList << item;
      }
      m_calibModel->appendRow(colItemList);
    }
    ui->btnAddRow->setEnabled(false);
    ui->btnDelRow->setEnabled(false);
  }

  else if (calibType == ECalibrateMethod::FourPointLogic) {
    for (int j = 0; j < 4; j++) {
      QList<QStandardItem *> colItemList;
      for (int i = 0; i < 6; i++) {
        QStandardItem *item = new QStandardItem;
        item->setData(0, Qt::EditRole);
        colItemList << item;
      }
      m_calibModel->appendRow(colItemList);
    }
    ui->btnAddRow->setEnabled(true);
    ui->btnDelRow->setEnabled(false);
  } else if (calibType == ECalibrateMethod::FivePointExp ||
             calibType == ECalibrateMethod::FivePointLogic ||
             calibType == ECalibrateMethod::FivePointPoly) {
    for (int j = 0; j < 5; j++) {
      QList<QStandardItem *> colItemList;
      for (int i = 0; i < 6; i++) {
        QStandardItem *item = new QStandardItem;
        item->setData(0, Qt::EditRole);
        colItemList << item;
      }
      m_calibModel->appendRow(colItemList);
    }
    ui->btnAddRow->setEnabled(true);
    ui->btnDelRow->setEnabled(false);
  }
}

void CalibPageWgt::on_btnCalcCalibCurve_clicked() {
  auto calibType =
      (ECalibrateMethod)ui->cbbCalibType->currentData().value<char>();
  auto calibPtr = CalAlgoAgent::instance().create(calibType);
  // int pointNum = CalDetail::pointSize(calibType);

  static std::vector<std::pair<double, double>> rcPairVectT1, rcPairVectT2,
      rcPairVectT3;
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    auto c1 = m_calibModel->data(m_calibModel->index(i, 0)).toDouble();
    auto c2 = m_calibModel->data(m_calibModel->index(i, 1)).toDouble();
    auto c3 = m_calibModel->data(m_calibModel->index(i, 2)).toDouble();
    auto c4 = m_calibModel->data(m_calibModel->index(i, 3)).toDouble();
    auto c5 = m_calibModel->data(m_calibModel->index(i, 4)).toDouble();
    auto c6 = m_calibModel->data(m_calibModel->index(i, 5)).toDouble();

    rcPairVectT1.push_back({c1, c2});
    rcPairVectT2.push_back({c3, c4});
    rcPairVectT3.push_back({c5, c6});
  }

  auto igPtr = GlobalData::instance().getItemGroup();

  QMap<ItemPo::ItemType, ItemPtr> itemPtrMap;
  for (auto itemPtr : igPtr->m_itemPtrVect) {
    if (!itemPtr->m_isDelete) itemPtrMap[itemPtr->m_itemType] = itemPtr;
  }

  switch (itemPtrMap.count()) {
    case 3:
      if (!calibPtr->init(rcPairVectT3)) {
        QMessageBox::warning(this, QString::fromLocal8Bit("提示"),
                             QString::fromLocal8Bit("项目T3标定失败!"));
      } else {
        auto itemPtr = itemPtrMap.value(ItemPo::IT_T1);
        const auto &params = calibPtr->paramVect();

        auto text =
            calParaStr(params, CalDetail::paramNameVect(calibPtr->calMethod()));
        itemPtr->m_calParam =
            CalibrateParam::cvtParam2Bytes(calibPtr->paramVect());
        ui->lblParamsShowT3->setText(text);
      }
    case 2:
      if (!calibPtr->init(rcPairVectT2)) {
        QMessageBox::warning(this, QString::fromLocal8Bit("提示"),
                             QString::fromLocal8Bit("项目T2标定失败!"));
      } else {
        auto itemPtr = itemPtrMap.value(ItemPo::IT_T1);
        const auto &params = calibPtr->paramVect();
        auto text =
            calParaStr(params, CalDetail::paramNameVect(calibPtr->calMethod()));
        itemPtr->m_calParam =
            CalibrateParam::cvtParam2Bytes(calibPtr->paramVect());
        ui->lblParamsShowT2->setText(text);
      }
    case 1:
      if (!calibPtr->init(rcPairVectT1)) {
        QMessageBox::warning(this, QString::fromLocal8Bit("提示"),
                             QString::fromLocal8Bit("项目T1标定失败!"));
      } else {
        auto itemPtr = itemPtrMap.value(ItemPo::IT_T1);
        const auto &params = calibPtr->paramVect();
        auto text =
            calParaStr(params, CalDetail::paramNameVect(calibPtr->calMethod()));
        itemPtr->m_calParam =
            CalibrateParam::cvtParam2Bytes(calibPtr->paramVect());
        ui->lblParamsShowT1->setText(text);
        updateGraphics(itemPtr);
      }
      break;
  }
}

void CalibPageWgt::on_btnAddRow_clicked() {
  QList<QStandardItem *> colItemList;
  for (int i = 0; i < 6; i++) {
    QStandardItem *item = new QStandardItem;
    item->setData(0, Qt::EditRole);
    colItemList << item;
  }
  m_calibModel->appendRow(colItemList);
  ui->btnDelRow->setEnabled(true);
}

void CalibPageWgt::on_btnDelRow_clicked() {
  m_calibModel->removeRow(m_calibModel->rowCount() - 1);

  auto calibType =
      (ECalibrateMethod)ui->cbbCalibType->currentData().value<char>();
  if (calibType == ECalibrateMethod::FourPointLogic) {
    if (m_calibModel->rowCount() == 4) {
      ui->btnDelRow->setEnabled(false);
      return;
    }
  } else {
    if (m_calibModel->rowCount() == 5) {
      ui->btnDelRow->setEnabled(false);
      return;
    }
  }
}

void CalibPageWgt::on_btnAddT1_clicked() {
  this->setRangeAdd(ui->tableVRangeT1, m_rangeModelT1);
}

void CalibPageWgt::on_btnMinusT1_clicked() {
  this->setRangeSub(ui->tableVRangeT1);
}

void CalibPageWgt::on_btnAddT2_clicked() {
  this->setRangeAdd(ui->tableVRangeT2, m_rangeModelT2);
}

void CalibPageWgt::on_btnMinusT2_clicked() {
  this->setRangeSub(ui->tableVRangeT2);
}

void CalibPageWgt::on_btnAddT3_clicked() {
  this->setRangeAdd(ui->tableVRangeT3, m_rangeModelT3);
}

void CalibPageWgt::on_btnMinusT3_clicked() {
  this->setRangeSub(ui->tableVRangeT3);
}

void CalibPageWgt::on_btnSave_clicked() {
  CalibDataPtrVect calibDataPtrVect;
  auto igPtr = GlobalData::instance().getItemGroup();
  for (const auto &itemPtr : igPtr->m_itemPtrVect) {
    calibDataPtrVect.append(itemPtr->m_calibDataPtrVect);
  }
  qx::dao::delete_by_id(calibDataPtrVect);

  updateViewToModel();
  qx::dao::save_with_all_relation(igPtr->m_itemPtrVect);
}

void CalibPageWgt::on_cbbDecimalT1_currentIndexChanged(int index) {
  ui->dsbxLineMinT1->setDecimals(index);
  ui->dsbxLineMaxT1->setDecimals(index);
  auto sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableVRangeT1->itemDelegateForColumn(0));
  sbx->setDecimals(index);
  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableVRangeT1->itemDelegateForColumn(1));
  sbx->setDecimals(index);

  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableViewCalib->itemDelegateForColumn(0));
  sbx->setDecimals(index);

  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableViewCalib->itemDelegateForColumn(1));
  sbx->setDecimals(index);
}

void CalibPageWgt::on_cbbDecimalT2_currentIndexChanged(int index) {
  ui->dsbxLineMinT2->setDecimals(index);
  ui->dsbxLineMaxT2->setDecimals(index);
  auto sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableVRangeT2->itemDelegateForColumn(0));
  sbx->setDecimals(index);
  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableVRangeT2->itemDelegateForColumn(1));
  sbx->setDecimals(index);

  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableViewCalib->itemDelegateForColumn(2));
  sbx->setDecimals(index);

  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableViewCalib->itemDelegateForColumn(3));
  sbx->setDecimals(index);
}

void CalibPageWgt::on_cbbDecimalT3_currentIndexChanged(int index) {
  ui->dsbxLineMinT3->setDecimals(index);
  ui->dsbxLineMaxT3->setDecimals(index);
  auto sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableVRangeT3->itemDelegateForColumn(0));
  sbx->setDecimals(index);
  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableVRangeT3->itemDelegateForColumn(1));
  sbx->setDecimals(index);

  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableViewCalib->itemDelegateForColumn(4));
  sbx->setDecimals(index);

  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableViewCalib->itemDelegateForColumn(5));
  sbx->setDecimals(index);
}

void CalibPageWgt::on_cbbVerifyItemSel_currentIndexChanged(int index) {
  static std::array<QComboBox *, 3> cbbDecArr = {
      ui->cbbDecimalT1, ui->cbbDecimalT2, ui->cbbDecimalT3};

  auto sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableViewVerify->itemDelegateForColumn(0));
  sbx->setDecimals(cbbDecArr[index]->currentIndex());
  sbx = static_cast<DoubleSpinBoxDelegate *>(
      ui->tableViewVerify->itemDelegateForColumn(1));
  sbx->setDecimals(cbbDecArr[index]->currentIndex());
}
