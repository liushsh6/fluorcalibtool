#include "EditPageWgt.h"

#include <QChartView>
#include <QGraphicsPixmapItem>
#include <QGraphicsProxyWidget>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSplineSeries>
#include <QStandardItemModel>
#include <QTableWidget>

#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
#include "Middle/Control/MainCtrl.h"
#include "Middle/Delegate/SpinBoxDelegate.h"
#include "Middle/Service/ReaCardSrv.h"
#include "Public/NetWork/Protocol/ContiMeas.h"
#include "Public/NetWork/TcpSocket.h"
#include "magic_enum.hpp"
#include "ui_EditPageWgt.h"

EditPageWgt::EditPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::EditPageWgt) {
  ui->setupUi(this);
  ui->splitter->setSizes({250, 1000});

  this->createChart();
  this->createSocket();
  this->createDataGui();

  // m_scene = new QGraphicsScene(this);
  // ui->graphicsView->setScene(m_scene);

  // QPixmap pm("/home/sjl/Pictures/inks/drawing.png");
  // pm = pm.scaled(pm.width() / 2, pm.height() / 2);
  // auto *pitem = new QGraphicsPixmapItem(pm);
  // pitem->setPos(0, 0);
  // m_scene->addItem(pitem);

  // auto *wp1 = new QGraphicsProxyWidget();
  // wp1->setWidget(new ItemWgt);
  // wp1->setPos(250, -30);
  // m_scene->addItem(wp1);

  // auto *wp2 = new QGraphicsProxyWidget();
  // wp2->setWidget(new ItemWgt);
  // wp2->setPos(250, 150);
  // m_scene->addItem(wp2);

  // auto *wp3 = new QGraphicsProxyWidget();
  // wp3->setWidget(new ItemWgt);
  // wp3->setPos(250, 330);
  // m_scene->addItem(wp3);
}

EditPageWgt::~EditPageWgt() { delete ui; }

void EditPageWgt::showEvent(QShowEvent *e) {
  auto igPtr = ReaCardSrv::instance().itemGroup();

  LOG_INFO << "peak size:" << igPtr->m_peakValuePtrVect.size();

  // [1]
  ui->cbbDevType->setCurrentIndex(igPtr->m_deviceType);
  ui->letBatch->setText(igPtr->m_batchNumber);
  ui->sbxSerial->setValue(igPtr->m_serialNumber);
  ui->detExpire->setDate(igPtr->m_expiration);
  ui->letCode->setText(igPtr->m_code);
  ui->letName->setText(igPtr->m_name);
  ui->sbxColle->setValue(igPtr->m_collectingPoints);

  // [2]
  auto stIdx = ui->cbbSampType->findData(igPtr->m_sampleType);
  ui->cbbSampType->setCurrentIndex(stIdx);
  auto ptIdx = ui->cbbPeakType->findData(igPtr->m_peakAlgor);
  ui->cbbPeakType->setCurrentIndex(ptIdx);
  ui->tableView->setColumnHidden(3, ui->cbbPeakType->currentData().toBool());

  ui->cbxIsRmBottom->setChecked(igPtr->m_isRemoveBase);
  ui->cbxIsTop->setChecked(igPtr->m_isToTop);
  ui->cbxIsBootom->setChecked(igPtr->m_isToBottom);
  ui->cbbTopType->setCurrentIndex(igPtr->m_topPeakType);
  ui->cbbBottomType->setCurrentIndex(igPtr->m_bottomPeakType);
  ui->sbxTopThreshold->setValue(igPtr->m_topThreshold);
  ui->sbxBottomThreshold->setValue(igPtr->m_bottomThreshold);

  // [3]
  m_cardTypeBtns->blockSignals(true);
  for (auto peakPtr : igPtr->m_peakValuePtrVect) {
    // LOG_DEBUG << peakPtr->m_peakType << !peakPtr->m_isDelete;

    m_cardTypeBtns->button(peakPtr->m_peakType)
        ->setChecked(!peakPtr->m_isDelete);

    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 0),
                         peakPtr->m_startPos);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 1),
                         peakPtr->m_endPos);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 2),
                         peakPtr->m_number);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 3),
                         peakPtr->m_defauPos);
    ui->tableView->setRowHidden(peakPtr->m_peakType, peakPtr->m_isDelete);
  }
  m_cardTypeBtns->blockSignals(false);

  QWidget::showEvent(e);
}

void EditPageWgt::hideEvent(QHideEvent *e) {
  updateViewToModel();
  QWidget::hideEvent(e);
}

void EditPageWgt::createChart() {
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

  axisX->setRange(0, ui->sbxColle->value());
  axisY->setRange(0, 65535);
  axisX->setTickCount(9);
  axisY->setTickCount(9);

  ui->chartView->setChart(chart);
}

void EditPageWgt::createSocket() {
  ui->lblNetSta->setStyleSheet("background-color:red");
  connect(&TcpSocket::instance(), &TcpSocket::stateChanged, this,
          &EditPageWgt::stateChanged);
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &EditPageWgt::frameReady);
}

void EditPageWgt::createDataGui() {
  m_peakModel = new QStandardItemModel(4, 4, this);

  m_peakModel->setHeaderData(0, Qt::Vertical, QString("C"));
  m_peakModel->setHeaderData(1, Qt::Vertical, QString("T1"));
  m_peakModel->setHeaderData(2, Qt::Vertical, QString("T2"));
  m_peakModel->setHeaderData(3, Qt::Vertical, QString("T3"));

  m_peakModel->setHeaderData(0, Qt::Vertical, PeakValuePo::PT_C, Qt::UserRole);
  m_peakModel->setHeaderData(1, Qt::Vertical, PeakValuePo::PT_T1, Qt::UserRole);
  m_peakModel->setHeaderData(2, Qt::Vertical, PeakValuePo::PT_T2, Qt::UserRole);
  m_peakModel->setHeaderData(3, Qt::Vertical, PeakValuePo::PT_T3, Qt::UserRole);

  m_peakModel->setHeaderData(0, Qt::Horizontal, QString::fromLocal8Bit("起始"));
  m_peakModel->setHeaderData(1, Qt::Horizontal, QString::fromLocal8Bit("结束"));
  m_peakModel->setHeaderData(2, Qt::Horizontal,
                             QString::fromLocal8Bit("取值数"));
  m_peakModel->setHeaderData(3, Qt::Horizontal,
                             QString::fromLocal8Bit("默认值"));

  ui->tableView->setModel(m_peakModel);
  ui->tableView->setItemDelegate(new SpinBoxDelegate());
  ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

  ui->tableView->hideColumn(3);

  // [1]
  ui->cbbSampType->addItem(QString::fromLocal8Bit("无"), ItemGroupPo::None);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("全血"),
                           ItemGroupPo::WholeBlood);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("血清"), ItemGroupPo::Serum);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("血浆"), ItemGroupPo::Plasma);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("毛发"), ItemGroupPo::Hair);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("尿液"), ItemGroupPo::Urine);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("粪便"), ItemGroupPo::Feces);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("脑脊液"),
                           ItemGroupPo::CerebrospinalFluid);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("关节液"),
                           ItemGroupPo::JointFluid);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("泪液"), ItemGroupPo::Tears);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("精液"), ItemGroupPo::Semen);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("前列腺液"),
                           ItemGroupPo::ProstateFluid);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("阴道分泌物"),
                           ItemGroupPo::VaginalSecretions);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("痰液"), ItemGroupPo::Sputum);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("唾液"), ItemGroupPo::Saliva);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("浆膜腔积液"),
                           ItemGroupPo::SerosalFluid);
  ui->cbbSampType->addItem(QString::fromLocal8Bit("其他"), ItemGroupPo::Others);

  // [2]
  ui->cbbPeakType->addItem(QString::fromLocal8Bit("峰值法"),
                           ItemGroupPo::PCM_Area);
  ui->cbbPeakType->addItem(QString::fromLocal8Bit("均值法"),
                           ItemGroupPo::PCM_Mean);

  // [3]
  m_cardTypeBtns = new QButtonGroup(this);
  m_cardTypeBtns->setExclusive(false);
  m_cardTypeBtns->addButton(ui->cbxC, PeakValuePo::PT_C);
  m_cardTypeBtns->addButton(ui->cbxT1, PeakValuePo::PT_T1);
  m_cardTypeBtns->addButton(ui->cbxT2, PeakValuePo::PT_T2);
  m_cardTypeBtns->addButton(ui->cbxT3, PeakValuePo::PT_T3);

  connect(m_cardTypeBtns,
          QOverload<QAbstractButton *, bool>::of(&QButtonGroup::buttonToggled),
          this, &EditPageWgt::onCardTypeBtnClicked);
}

void EditPageWgt::updateViewToModel() {
  auto igPtr = ReaCardSrv::instance().itemGroup();

  // [1]
  igPtr->m_deviceType = (ItemGroupPo::DeviceType)ui->cbbDevType->currentIndex();
  igPtr->m_batchNumber = ui->letBatch->text();
  igPtr->m_serialNumber = ui->sbxSerial->value();
  igPtr->m_expiration = ui->detExpire->date();
  igPtr->m_code = ui->letCode->text();
  igPtr->m_name = ui->letName->text();
  igPtr->m_collectingPoints = ui->sbxColle->value();

  // [2]
  igPtr->m_sampleType =
      (ItemGroupPo::SampleType)ui->cbbSampType->currentData().toInt();
  igPtr->m_peakAlgor =
      (ItemGroupPo::PeakAlgor)ui->cbbPeakType->currentData().toInt();

  igPtr->m_isRemoveBase = ui->cbxIsRmBottom->isChecked();
  igPtr->m_isToTop = ui->cbxIsTop->isChecked();
  igPtr->m_isToBottom = ui->cbxIsBootom->isChecked();
  igPtr->m_topPeakType = (ItemGroupPo::PeakType)ui->cbbTopType->currentIndex();
  igPtr->m_bottomPeakType =
      (ItemGroupPo::PeakType)ui->cbbBottomType->currentIndex();
  igPtr->m_topThreshold = ui->sbxTopThreshold->value();
  igPtr->m_bottomThreshold = ui->sbxBottomThreshold->value();

  if (igPtr->m_peakValuePtrVect.size() != 4) return;

  auto peakMap = ReaCardSrv::instance().peakPtrMap();
  auto itemMap = ReaCardSrv::instance().itemPtrMap();
  for (int i = 0; i < m_peakModel->rowCount(); i++) {
    auto peakPtr = igPtr->m_peakValuePtrVect[i];

    //[1]
    peakPtr->m_peakType = static_cast<PeakValuePo::PeakType>(i);
    peakPtr->m_startPos = m_peakModel->data(m_peakModel->index(i, 0)).toUInt();
    peakPtr->m_endPos = m_peakModel->data(m_peakModel->index(i, 1)).toUInt();
    peakPtr->m_number = m_peakModel->data(m_peakModel->index(i, 2)).toUInt();
    peakPtr->m_defauPos = m_peakModel->data(m_peakModel->index(i, 3)).toUInt();
    peakPtr->m_isDelete = ui->tableView->isRowHidden(i);

    //[2]
    auto peakType_ = m_peakModel->headerData(i, Qt::Vertical, Qt::UserRole);
    auto peakType = static_cast<PeakValuePo::PeakType>(peakType_.toInt());
    if (peakMap.contains(peakType)) {
      peakMap[peakType]->m_isDelete = ui->tableView->isRowHidden(i);

      // TODO:判断项目是否存在
      switch (peakType) {
        case PeakValuePo::PT_T1:
          itemMap[ItemPo::IT_T1]->m_isDelete = ui->tableView->isRowHidden(i);
          break;
        case PeakValuePo::PT_T2:
          itemMap[ItemPo::IT_T2]->m_isDelete = ui->tableView->isRowHidden(i);
          break;
        case PeakValuePo::PT_T3:
          itemMap[ItemPo::IT_T3]->m_isDelete = ui->tableView->isRowHidden(i);
          break;
        default:
          break;
      }
    }
  }
}

void EditPageWgt::stateChanged(QAbstractSocket::SocketState sta) {
  if (QAbstractSocket::ConnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:green");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器已连接"));
  } else if (QAbstractSocket::UnconnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:red");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器未连接"));
  }
}

void EditPageWgt::on_btnStartMeasure_clicked() {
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
  // ui->widgetA->setEnabled(false);
  // ui->groupBoxDataCollect->setEnabled(false);
  // ui->groupBoxReagentCard->setEnabled(false);

  ContiMeasRqs rqs;
  rqs.m_count = ui->sbxColle->value();
  rqs.m_times = ui->sbxTimes->value();
  TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure, rqs.toJson());
}

void EditPageWgt::frameReady(Instruction instruction, QByteArray buf) {
  if (instruction == Instruction::ContinuousMeasure) {
    auto chart = ui->chartView->chart();
    auto axisX = chart->axes(Qt::Horizontal).first();
    auto axisY = chart->axes(Qt::Vertical).first();

    ContiMeasRpy rpy;
    if (rpy.jsonFrom(buf)) {
      QLineSeries *series = new QLineSeries(chart);
      for (int i = 0; i < rpy.m_data.size(); i += 2) {
        uint16_t yDat =
            ((uchar)rpy.m_data.at(i) << 8) + (uchar)rpy.m_data.at(i + 1);
        series->append(i / 2, yDat);
      }
      chart->addSeries(series);
      series->attachAxis(axisX);
      series->attachAxis(axisY);

      m_testTimes++;
      ui->lblCurTimes->setText(QString::number(m_testTimes));
      if (m_testTimes >= ui->sbxTimes->value()) {
        MainCtrl::instance().mainWin()->setEnabled(true);
        // ui->widgetA->setEnabled(true);
        // ui->groupBoxDataCollect->setEnabled(true);
        // ui->groupBoxReagentCard->setEnabled(true);
      }
    }
  }
}

void EditPageWgt::onCardTypeBtnClicked(QAbstractButton *btn, bool checked) {
  if (btn == ui->cbxT1) {
    m_cardTypeBtns->blockSignals(true);
    ui->cbxT1->setChecked(true);
    m_cardTypeBtns->blockSignals(false);
    return;
  } else if (btn == ui->cbxT2) {
    if (checked == false && ui->cbxT3->isChecked()) {
      m_cardTypeBtns->blockSignals(true);
      ui->cbxT2->setChecked(true);
      m_cardTypeBtns->blockSignals(false);
      return;
    }
  } else if (btn == ui->cbxT3) {
    if (checked == true && !ui->cbxT2->isChecked()) {
      m_cardTypeBtns->blockSignals(true);
      ui->cbxT3->setChecked(false);
      m_cardTypeBtns->blockSignals(false);
      return;
    }
  }

  auto btnId = m_cardTypeBtns->id(btn);
  ui->tableView->setRowHidden(btnId, !checked);
}

void EditPageWgt::on_cbxIsTop_toggled(bool checked) {
  ui->cbbTopType->setEnabled(checked);
  ui->sbxTopThreshold->setEnabled(checked);
}

void EditPageWgt::on_cbxIsBootom_toggled(bool checked) {
  ui->cbbBottomType->setEnabled(checked);
  ui->sbxBottomThreshold->setEnabled(checked);
}

void EditPageWgt::on_cbbPeakType_currentIndexChanged(int index) {
  ui->tableView->setColumnHidden(3, index);
}

void EditPageWgt::on_btnSave_clicked() {
  updateViewToModel();
  auto igPtr = ReaCardSrv::instance().itemGroup();
  qx::dao::save_with_all_relation(igPtr);
}

void EditPageWgt::on_sbxColle_valueChanged(int arg1) {
  auto chart = ui->chartView->chart();
  auto axisX = chart->axes(Qt::Horizontal).first();
  axisX->setRange(0, arg1);
}
