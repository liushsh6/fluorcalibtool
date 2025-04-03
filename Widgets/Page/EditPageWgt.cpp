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

#include "Database/Po/PeakValuePo.h"
#include "MVD/Delegate/SpinBoxDelegate.h"
#include "Public/Common/GlobalData.h"
#include "Public/NetWork/Protocol/ContiMeas.h"
#include "Public/NetWork/TcpSocket.h"
#include "Widgets/Reagent/ItemWgt.h"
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
  auto igPtr = GlobalData::instance().getItemGroup();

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
  // m_peakModel->clear();
  m_cardTypeBtns->blockSignals(true);
  ui->cbxC->setChecked(false);
  ui->cbxT1->setChecked(false);
  ui->cbxT2->setChecked(false);
  ui->cbxT3->setChecked(false);
  ui->tableView->setRowHidden(0, true);
  ui->tableView->setRowHidden(1, true);
  ui->tableView->setRowHidden(2, true);
  ui->tableView->setRowHidden(3, true);
  for (auto peakPtr : igPtr->m_peakValuePtrVect) {
    m_cardTypeBtns->button(peakPtr->m_peakType)->setChecked(true);

    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 0),
                         peakPtr->m_startPos);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 1),
                         peakPtr->m_endPos);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 2),
                         peakPtr->m_number);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 3),
                         peakPtr->m_defauPos);
    ui->tableView->setRowHidden(peakPtr->m_peakType, false);

    // m_peakModel->appendRow(list);
  }
  m_cardTypeBtns->blockSignals(false);

  // [4]

  QWidget::showEvent(e);
}

void EditPageWgt::hideEvent(QHideEvent *e) {
  /* xxx */
  QWidget::hideEvent(e);
}

void EditPageWgt::createChart() {
  QChart *chart = new QChart();
  chart->setTitle(QString::fromLocal8Bit("原始数据"));
  chart->legend()->hide();

  // chart->createDefaultAxes();
  // chart->axes(Qt::Horizontal).first()->setRange(0, 600);
  // chart->axes(Qt::Vertical).first()->setRange(0, 65535);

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
  m_peakTypeToStr = {
      {PeakValuePo::PT_C, "C"},
      {PeakValuePo::PT_C, "T1"},
      {PeakValuePo::PT_C, "T2"},
      {PeakValuePo::PT_C, "T3"},
  };

  m_peakModel = new QStandardItemModel(4, 4, this);

  m_peakModel->setHeaderData(0, Qt::Vertical, QString("C"));
  m_peakModel->setHeaderData(1, Qt::Vertical, QString("T1"));
  m_peakModel->setHeaderData(2, Qt::Vertical, QString("T2"));
  m_peakModel->setHeaderData(3, Qt::Vertical, QString("T3"));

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
    QMessageBox::warning(this, QString::fromLocal8Bit("警告"),
                         QString::fromLocal8Bit("请先连接仪器"));
    return;
  }

  m_testTimes = 0;
  ui->chartView->chart()->removeAllSeries();
  ui->widgetA->setEnabled(false);
  ui->groupBoxDataCollect->setEnabled(false);
  ui->groupBoxReagentCard->setEnabled(false);

  ContiMeasRqs rqs;
  rqs.m_count = ui->sbxColle->value();
  rqs.m_times = ui->sbxTimes->value();
  TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure, rqs.toJson());
}

void EditPageWgt::frameReady(Instruction instruction, QByteArray buf) {
  if (instruction == Instruction::ContinuousMeasure) {
    auto chart = ui->chartView->chart();

    ContiMeasRpy rpy;
    if (rpy.jsonFrom(buf)) {
      QLineSeries *series = new QLineSeries(chart);
      for (int i = 0; i < rpy.m_data.size(); i += 2) {
        uint16_t yDat =
            ((uchar)rpy.m_data.at(i) << 8) + (uchar)rpy.m_data.at(i + 1);
        series->append(i, yDat);
      }
      chart->addSeries(series);

      chart->createDefaultAxes();
      chart->axes(Qt::Horizontal).first()->setRange(0, 600);
      chart->axes(Qt::Vertical).first()->setRange(0, 65535);

      m_testTimes++;
      ui->lblCurTimes->setText(QString::number(m_testTimes));
      if (m_testTimes >= ui->sbxTimes->value()) {
        ui->widgetA->setEnabled(true);
        ui->groupBoxDataCollect->setEnabled(true);
        ui->groupBoxReagentCard->setEnabled(true);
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

#if 0
  auto igPtr = GlobalData::instance().getItemGroup();
  if (checked) {  // false ->true
    PeakValuePtr peakPtr(new PeakValuePo);
    peakPtr->m_peakType = PeakValuePo::PeakType(btnId);
    peakPtr->m_startPos = 0;
    peakPtr->m_defauPos = 50;
    peakPtr->m_endPos = 100;
    peakPtr->m_number = 20;

    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 0),
                         peakPtr->m_startPos);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 1),
                         peakPtr->m_endPos);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 2),
                         peakPtr->m_number);
    m_peakModel->setData(m_peakModel->index(peakPtr->m_peakType, 3),
                         peakPtr->m_defauPos);

    igPtr->m_peakValuePtrVect << peakPtr;
  } else {  // true -> false
    for (auto peakPtr : igPtr->m_peakValuePtrVect) {
      if (peakPtr->m_peakType == btnId) {
        igPtr->m_peakValuePtrVect.removeOne(peakPtr);
        break;
      }
    }
  }
  qDebug() << igPtr->m_peakValuePtrVect.size();
#endif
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
  auto igPtr = GlobalData::instance().getItemGroup();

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

  // [3]
  struct CompareByType {
    bool operator()(const PeakValuePtr ptrA, const PeakValuePtr ptrB) const {
      return ptrA->m_peakType < ptrB->m_peakType;
    }
  };

  std::set<PeakValuePtr, CompareByType> viewSet;
  for (int i = 0; i < m_peakModel->rowCount(); i++) {
    // LOG_DEBUG << i << ui->tableView->isRowHidden(i);

    if (ui->tableView->isRowHidden(i)) continue;

    PeakValuePtr ptr(new PeakValuePo());
    ptr->m_peakType = static_cast<PeakValuePo::PeakType>(i);
    ptr->m_startPos = m_peakModel->data(m_peakModel->index(i, 0)).toUInt();
    ptr->m_endPos = m_peakModel->data(m_peakModel->index(i, 1)).toUInt();
    ptr->m_number = m_peakModel->data(m_peakModel->index(i, 2)).toUInt();
    ptr->m_defauPos = m_peakModel->data(m_peakModel->index(i, 3)).toUInt();
    viewSet.insert(ptr);
  }

  std::set<PeakValuePtr, CompareByType> memSet;
  for (const auto &obj :
       GlobalData::instance().getItemGroup()->m_peakValuePtrVect)
    memSet.insert(obj);

  std::vector<PeakValuePtr> onlyInView, onlyInMem;
  std::set_difference(viewSet.begin(), viewSet.end(), memSet.begin(),
                      memSet.end(), std::back_inserter(onlyInView),
                      CompareByType());
  std::set_difference(memSet.begin(), memSet.end(), viewSet.begin(),
                      viewSet.end(), std::back_inserter(onlyInMem),
                      CompareByType());

  for (auto &value : viewSet) {
    LOG_DEBUG << "view set:" << value->m_peakType;
  }
  for (auto &value : memSet) {
    LOG_DEBUG << "mem set:" << value->m_peakType;
  }

  for (auto ptr : onlyInView) {
    LOG_DEBUG << "only In View" << ptr->m_peakType;
  }

  for (auto ptr : onlyInMem) {
    LOG_DEBUG << "only In Mem" << ptr->m_peakType;
  }

  qx::dao::delete_by_id(onlyInMem);

  // qx::dao::save_with_all_relation(igPtr);
}
