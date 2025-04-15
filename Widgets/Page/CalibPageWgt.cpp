#include "CalibPageWgt.h"

#include <QBuffer>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QValueAxis>

#include "Common/GlobalEnum.h"
#include "Database/Po/CalibDataPo.h"
#include "Database/Po/ItemPo.h"
#include "Database/Po/RangePo.h"
#include "Middle/Control/MainCtrl.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/SpinBoxDelegate.h"
#include "Middle/Service/ReaCardSrv.h"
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

  this->createChart();
  this->createSocket();
  this->createDataGui();
}

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::showEvent(QShowEvent *e) {
  ReaCardSrv::instance().initItemData();

  // 1.项目组数据
  auto igPtr = ReaCardSrv::instance().itemGroup();
  auto itemMap = ReaCardSrv::instance().itemPtrMap();

  auto cbbIdx = ui->cbbCalibType->findData((char)igPtr->m_calibMethon);
  ui->cbbCalibType->setCurrentIndex(cbbIdx);
  ui->cbbVerifyItemSel->setCurrentIndex(0);

  auto chart = ui->chartView->chart();
  auto axisX = chart->axes(Qt::Horizontal).first();
  axisX->setRange(0, igPtr->m_collectingPoints);

  qApp->processEvents();

  // 2.控制界面显示
  for (auto key : itemMap.keys()) {
    auto col = int(itemMap[key]->m_itemType) * 2;
    while (m_calibModel->rowCount() < itemMap[key]->m_calibDataPtrVect.size()) {
      // LOG_DEBUG << m_calibModel->rowCount()
      //           << itemMap[key]->m_calibDataPtrVect.size();

      on_btnAddRow_clicked();
    }

    if (!itemMap[key]->m_isDelete) {
      // 控制UI
      auto &itemWgt = m_itemWgtMap[key];
      ui->toolBox->addItem(itemWgt.m_toolWgt, itemWgt.m_name);
      ui->tabWidget->addTab(itemWgt.m_graphWgt, itemWgt.m_name);
      ui->cbbVerifyItemSel->addItem(itemWgt.m_name, key);

      // 填写项目内容
      itemWgt.m_toolWgt->setItemPtr(itemMap[key]);
      itemWgt.m_graphWgt->setItemPtr(itemMap[key], igPtr->m_calibMethon);

      // 定标数据
      for (int row = 0; row < itemMap[key]->m_calibDataPtrVect.size(); row++) {
        m_calibModel->setData(
            m_calibModel->index(row, col),
            itemMap[key]->m_calibDataPtrVect.at(row)->m_reaction);
        m_calibModel->setData(
            m_calibModel->index(row, col + 1),
            itemMap[key]->m_calibDataPtrVect.at(row)->m_density);

        // m_calibModel->item(row, col)->setEditable(true);
        // m_calibModel->item(row, col + 1)->setEditable(true);
      }
    } else {
      for (int row = 0; row < m_calibModel->rowCount(); row++) {
        m_calibModel->setData(m_calibModel->index(row, col), 0);
        m_calibModel->setData(m_calibModel->index(row, col + 1), 0);

        // m_calibModel->item(row, col)->setEditable(false);
        // m_calibModel->item(row, col + 1)->setEditable(false);
      }
    }
  }

#if 1

  ItemGroupPo po;

  // (*igPtr).m_itemPtrVect.first()->m_calibDataPtrVect.clear();

  LOG_DEBUG << (*igPtr).m_name << (*igPtr).m_itemPtrVect.size()
            << (*igPtr).m_peakValuePtrVect.size();

  QByteArray byteArr;

  QBuffer buffer1(&byteArr);
  buffer1.open(QIODevice::WriteOnly);
  QDataStream in(&buffer1);
  in.setVersion(QDataStream::Qt_4_0);
  in << *igPtr;
  buffer1.close();

  int len0 = byteArr.size();
  QByteArray data = qCompress(byteArr);
  int len1 = data.size();
  data.prepend(QByteArray::number(data.size()));
  int len2 = data.size();

  LOG_DEBUG << len0 << len1 << len2 << data.toHex();

  QBuffer buffer2(&byteArr);
  buffer2.open(QIODevice::ReadOnly);
  QDataStream out(&buffer2);
  out.setVersion(QDataStream::Qt_4_0);
  out >> po;
  buffer2.close();

  LOG_DEBUG << po.m_name << po.m_itemPtrVect.size()
            << po.m_peakValuePtrVect.size();
#endif

  QWidget::showEvent(e);
}

void CalibPageWgt::hideEvent(QHideEvent *e) {
  // updateViewToModel();

  while (ui->toolBox->count() > 0) {
    ui->toolBox->removeItem(0);
    ui->tabWidget->removeTab(1);
    ui->cbbVerifyItemSel->removeItem(0);
  }

  QWidget::hideEvent(e);
}

void CalibPageWgt::createChart() {
  //[0]
  QChart *chart = new QChart();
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
}

void CalibPageWgt::createSocket() {
  ui->lblNetSta->setStyleSheet("background-color:red");
  connect(&TcpSocket::instance(), &TcpSocket::stateChanged, this,
          &CalibPageWgt::stateChanged);
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &CalibPageWgt::frameReady);
}

void CalibPageWgt::createDataGui() {
  while (ui->toolBox->count() > 0) {
    ui->toolBox->removeItem(0);
  }

  m_itemWgtMap = {
      {ItemPo::IT_T1,
       {QString::fromLocal8Bit("项目T1"), new ItemEditWgt(),
        new ItemGraphWgt()}},
      {ItemPo::IT_T2,
       {QString::fromLocal8Bit("项目T2"), new ItemEditWgt(),
        new ItemGraphWgt()}},
      {ItemPo::IT_T3,
       {QString::fromLocal8Bit("项目T3"), new ItemEditWgt(),
        new ItemGraphWgt()}},
  };
  for (auto itemWgt : m_itemWgtMap.values()) {
    connect(itemWgt.m_toolWgt, &ItemEditWgt::decimalsChange, this,
            &CalibPageWgt::decimalChanged);
  }

  //[0]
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

  //[1]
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
  on_btnClear_clicked();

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

void CalibPageWgt::updateViewToModel() {
  auto igPtr = ReaCardSrv::instance().itemGroup();
  auto itemMap = ReaCardSrv::instance().itemPtrMap();

  igPtr->m_calibMethon =
      (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();

  for (auto key : itemMap.keys()) {
    if (!itemMap[key]->m_isDelete) {
      m_itemWgtMap[key].m_toolWgt->saveItem();
      m_itemWgtMap[key].m_graphWgt->saveItem();

      auto col = int(itemMap[key]->m_itemType) * 2;
      // itemMap[key]->m_calibDataPtrVect.clear();
      for (int row = 0; row < m_calibModel->rowCount(); row++) {
        CalibDataPtr calibPtr(new CalibDataPo);
        calibPtr->m_reaction =
            m_calibModel->data(m_calibModel->index(row, col)).toDouble();
        calibPtr->m_density =
            m_calibModel->data(m_calibModel->index(row, col + 1)).toDouble();
        calibPtr->m_itemPtr = itemMap[key];

        itemMap[key]->m_calibDataPtrVect << calibPtr;
      }
    }
  }
}

void CalibPageWgt::on_btnStartMeasure_clicked() {
  auto igPtr = ReaCardSrv::instance().itemGroup();

  if (!TcpSocket::instance().isConnection()) {
    int rst = QMessageBox::question(
        this, QString::fromLocal8Bit("警告"),
        QString::fromLocal8Bit("请先连接仪器，是否去连接仪器？"));
    if (rst == QMessageBox::Yes) {
      MainCtrl::instance().mainWin()->on_actionInstr_triggered();
    }
    return;
  }

  m_testTimes = 0;
  ui->chartView->chart()->removeAllSeries();
  MainCtrl::instance().mainWin()->setEnabled(false);

  CalibMeasRqs rqs;
  rqs.m_times = m_calibModel->rowCount();
  rqs.m_count = igPtr->m_collectingPoints;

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
  if (instruction == Instruction::CalibrationMeasure) {
    auto chart = ui->chartView->chart();
    auto axisX = chart->axes(Qt::Horizontal).first();
    auto axisY = chart->axes(Qt::Vertical).first();

    CalibMeasRpy rpy;
    if (rpy.jsonFrom(buf)) {
      QLineSeries *series = new QLineSeries(chart);
      for (int i = 0; i < rpy.m_data.size(); i += 2) {
        uint16_t yDat =
            ((uchar)rpy.m_data.at(i) << 8) + (uchar)rpy.m_data.at(i + 1);
        series->append(i / 2, yDat);
      }
      series->setName(QString::fromLocal8Bit("溶液%1").arg(m_testTimes + 1));
      chart->addSeries(series);
      series->attachAxis(axisX);
      series->attachAxis(axisY);

      m_testTimes++;
      if (m_testTimes >= m_calibModel->rowCount()) {
        MainCtrl::instance().mainWin()->setEnabled(true);
        // ui->widgetA->setEnabled(true);
        // ui->groupBoxDataCollect->setEnabled(true);
        // ui->groupBoxReagentCard->setEnabled(true);

        const auto markers = chart->legend()->markers();
        for (QLegendMarker *marker : markers) {
          connect(marker, &QLegendMarker::clicked, this,
                  &CalibPageWgt::handleMarkerClicked);
        }
      }
    }
  }
}

void CalibPageWgt::decimalChanged(int dec) {
  auto wgt = qobject_cast<ItemEditWgt *>(sender());
  for (auto key : m_itemWgtMap.keys()) {
    if (m_itemWgtMap[key].m_toolWgt == wgt) {
      auto col = int(key) * 2;
      auto delegate = ui->tableViewCalib->itemDelegateForColumn(col);
      auto sbx = static_cast<DoubleSpinBoxDelegate *>(delegate);
      if (sbx) sbx->setDecimals(dec);

      delegate = ui->tableViewCalib->itemDelegateForColumn(col + 1);
      sbx = static_cast<DoubleSpinBoxDelegate *>(delegate);
      if (sbx) sbx->setDecimals(dec);
    }
  }
}

void CalibPageWgt::handleMarkerClicked() {
  auto marker = qobject_cast<QLegendMarker *>(sender());
  Q_ASSERT(marker);

  switch (marker->type()) {
    case QLegendMarker::LegendMarkerTypeXY: {
      marker->series()->setVisible(!marker->series()->isVisible());
      marker->setVisible(true);

      // Dim the marker, if series is not visible
      qreal alpha = 1.0;

      if (!marker->series()->isVisible()) alpha = 0.5;

      QColor color;
      QBrush brush = marker->labelBrush();
      color = brush.color();
      color.setAlphaF(alpha);
      brush.setColor(color);
      marker->setLabelBrush(brush);

      brush = marker->brush();
      color = brush.color();
      color.setAlphaF(alpha);
      brush.setColor(color);
      marker->setBrush(brush);

      QPen pen = marker->pen();
      color = pen.color();
      color.setAlphaF(alpha);
      pen.setColor(color);
      marker->setPen(pen);

      break;
    }
    default: {
      qDebug("Unknown marker type");
      break;
    }
  }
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

  // int pointNum = CalDetail::pointSize(calibType);

  QMap<ItemPo::ItemType, std::vector<std::pair<double, double>>> rcPairVect;
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    auto c1 = m_calibModel->data(m_calibModel->index(i, 0)).toDouble();
    auto c2 = m_calibModel->data(m_calibModel->index(i, 1)).toDouble();
    auto c3 = m_calibModel->data(m_calibModel->index(i, 2)).toDouble();
    auto c4 = m_calibModel->data(m_calibModel->index(i, 3)).toDouble();
    auto c5 = m_calibModel->data(m_calibModel->index(i, 4)).toDouble();
    auto c6 = m_calibModel->data(m_calibModel->index(i, 5)).toDouble();

    rcPairVect[ItemPo::IT_T1].push_back({c1, c2});
    rcPairVect[ItemPo::IT_T2].push_back({c3, c4});
    rcPairVect[ItemPo::IT_T3].push_back({c5, c6});
  }

  auto itMap = ReaCardSrv::instance().itemPtrMap();
  for (auto itemPtr : itMap) {
    if (!itemPtr->m_isDelete) {
      auto calPtr = CalAlgoAgent::instance().create(calibType);
      if (calPtr->init(rcPairVect[itemPtr->m_itemType])) {
        auto *graphWgt = m_itemWgtMap[itemPtr->m_itemType].m_graphWgt;

        graphWgt->setText(calibType, calPtr->paramVect());
        graphWgt->setGraph(calibType, rcPairVect[itemPtr->m_itemType],
                           calPtr->paramVect());
      }
    }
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

void CalibPageWgt::on_btnSave_clicked() {
  auto igPtr = ReaCardSrv::instance().itemGroup();
  auto itemMap = ReaCardSrv::instance().itemPtrMap();

  // 删除全部旧定标数据
  CalibDataPtrVect calibDataPtrVect;
  for (const auto &itemPtr : igPtr->m_itemPtrVect) {
    calibDataPtrVect.append(itemPtr->m_calibDataPtrVect);
    itemPtr->m_calibDataPtrVect.clear();
  }
  qx::dao::delete_by_id(calibDataPtrVect);

  igPtr->m_calibMethon =
      (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();

  for (auto key : itemMap.keys()) {
    if (!itemMap[key]->m_isDelete) {
      m_itemWgtMap[key].m_toolWgt->saveItem();
      m_itemWgtMap[key].m_graphWgt->saveItem();

      auto col = int(itemMap[key]->m_itemType) * 2;
      // itemMap[key]->m_calibDataPtrVect.clear();
      for (int row = 0; row < m_calibModel->rowCount(); row++) {
        CalibDataPtr calibPtr(new CalibDataPo);
        calibPtr->m_reaction =
            m_calibModel->data(m_calibModel->index(row, col)).toDouble();
        calibPtr->m_density =
            m_calibModel->data(m_calibModel->index(row, col + 1)).toDouble();
        calibPtr->m_itemPtr = itemMap[key];

        itemMap[key]->m_calibDataPtrVect << calibPtr;
      }
    }
  }

  qx::dao::save_with_all_relation(igPtr->m_itemPtrVect);

  // LOG_DEBUG << igPtr->m_itemPtrVect.size()
  //           << igPtr->m_itemPtrVect.first()->m_calibDataPtrVect.size()
  //           << igPtr->m_itemPtrVect.first()->m_rangePtrVect.size();
  // for (auto itemPtr : igPtr->m_itemPtrVect) {
  //   for (auto calibPtr : itemPtr->m_calibDataPtrVect) {
  //     LOG_DEBUG << calibPtr->m_id;
  //   }
  // }
}

void CalibPageWgt::on_btnClear_clicked() {
  for (int i = 0; i < m_verifyModel->rowCount(); i++) {
    for (int j = 0; j < m_verifyModel->columnCount(); j++) {
      m_verifyModel->setData(m_verifyModel->index(i, j), 0);
    }
  }
}

void CalibPageWgt::on_btnCalcSlob_clicked() {
  auto itemType = (ItemPo::ItemType)ui->cbbVerifyItemSel->currentData().toInt();
  auto method = (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();
  auto calPtr = CalAlgoAgent::instance().create(method);
  if (calPtr->init(m_itemWgtMap[itemType].m_graphWgt->paramsVect())) {
    for (int i = 0; i < m_verifyModel->rowCount(); i++) {
      double y = 0;
      double x = m_verifyModel->data(m_verifyModel->index(i, 0)).toDouble();
      if (x == 0) continue;
      if (calPtr->calcR(x, y)) {
        m_verifyModel->setData(m_verifyModel->index(i, 1), y);
      }
    }
  }
}

void CalibPageWgt::on_btnCalcAbs_clicked() {
  auto itemType = (ItemPo::ItemType)ui->cbbVerifyItemSel->currentData().toInt();
  auto method = (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();
  auto calPtr = CalAlgoAgent::instance().create(method);

  if (calPtr->init(m_itemWgtMap[itemType].m_graphWgt->paramsVect())) {
    for (int i = 0; i < m_verifyModel->rowCount(); i++) {
      double x = 0;
      double y = m_verifyModel->data(m_verifyModel->index(i, 1)).toDouble();
      if (y == 0) continue;

      double min, max;
      m_itemWgtMap[itemType].m_toolWgt->getLineRange(min, max);

      if (calPtr->calcC(y, x, min, max)) {
        m_verifyModel->setData(m_verifyModel->index(i, 0), x);
      }
    }
  }
}
