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
}

MeasPageWgt::~MeasPageWgt() { delete ui; }

void MeasPageWgt::onEnter(EPageModel) {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  ui->listSubItem->clear();
  for (auto siPtr : ptr->m_subItemPtrVect) {
    ui->listSubItem->addItem(siPtr->m_name);
  }
  ui->listSubItem->setCurrentRow(0);

  ui->listSampType->clear();
  for (auto stPtr : ptr->m_sampTypePtrVect) {
    ui->listSampType->addItem(enumToUiString(stPtr->m_sampType));
  }
  ui->listSampType->setCurrentRow(0);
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
}

void MeasPageWgt::on_btnMeasure_clicked() {
  if (!TcpSocket::instance().isConnection()) {
    QMessageBox::warning(this, tr("警告"), tr("未连接到仪器！"));

    return;
  }

  // ui->chartView->chart()->removeAllSeries();
  // MainCtrl::instance().mainWin()->setEnabled(false);

  const auto igPtr = DataSrv::instance().itemPtr();

  ContiMeasRqs rqs;
  rqs.m_count = igPtr->m_collectingPoints;
  rqs.m_times = 1;
  TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure, rqs.toJson());
}
