#include "MeasPageWgt.h"

#include <QMessageBox>
#include <QValueAxis>

#include "Database/Po/SampTypePo.h"
#include "Middle/Service/DataSrv.h"
#include "NetWork/Protocol/ContiMeas.h"
#include "Public/NetWork/TcpSocket.h"
#include "ui_MeasPageWgt.h"

MeasPageWgt::MeasPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::MeasPageWgt) {
  ui->setupUi(this);

  this->initUi();
  this->initNetWork();
}

MeasPageWgt::~MeasPageWgt() { delete ui; }

void MeasPageWgt::onEnter(EPageModel) {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  ui->listSubItem->blockSignals(true);
  ui->listSubItem->clear();
  for (auto siPtr : ptr->m_subItemPtrVect) {
    ui->listSubItem->addItem(siPtr->m_name);
  }
  ui->listSubItem->setCurrentRow(0);
  ui->listSubItem->blockSignals(false);

  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  for (auto stPtr : ptr->m_sampTypePtrVect) {
    ui->listSampType->addItem(enumToUiString(stPtr->m_sampType));
  }
  ui->listSampType->setCurrentRow(0);
  ui->listSampType->blockSignals(false);

  this->onSwitchRawData();
}

void MeasPageWgt::frameReady(TcpSocket::EventType event,
                             Instruction instruction, QByteArray data) {
  emit changeEnable(true);

  // 超时处理
  if (event == TcpSocket::DE_Timeout) return;
}

void MeasPageWgt::onSwitchRawData() {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->m_sampTypePtrVect[sampTypeRow];
  int solubIdx = ui->cbbSolNo->currentIndex() + 1;

  // 查出历史原始数据
  qx_query query;
  query.where("sub_item_id")
      .isEqualTo((int)subItem->m_id)
      .and_("samp_type_id")
      .isEqualTo((int)sampType->m_id)
      .and_("solub_idx")
      .isEqualTo(solubIdx);
}

void MeasPageWgt::initUi() {
  QChart *chart = new QChart();
  chart->setTitle(tr("原始数据"));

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

  connect(ui->listSubItem, &QListWidget::currentRowChanged, this,
          &MeasPageWgt::onSwitchRawData);
  connect(ui->listSampType, &QListWidget::currentRowChanged, this,
          &MeasPageWgt::onSwitchRawData);
}

void MeasPageWgt::initNetWork() {
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &MeasPageWgt::frameReady);
}

void MeasPageWgt::on_btnMeasure_clicked() {
  if (!TcpSocket::instance().isConnection()) {
    QMessageBox::warning(this, tr("警告"), tr("未连接到仪器！"));

    return;
  }

  emit changeEnable(false);

  const auto igPtr = DataSrv::instance().itemPtr();
  ContiMeasRqs rqs;
  rqs.m_count = igPtr->m_collectingPoints;
  rqs.m_times = ui->sbxCount->value();
  TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure, rqs.toJson());
}
