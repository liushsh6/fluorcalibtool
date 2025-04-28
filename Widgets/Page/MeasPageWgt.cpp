#include "MeasPageWgt.h"

#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QValueAxis>
#include <cmath>

#include "CalAlgo/MeasAlgoSrv.h"
#include "Middle/Control/MainCtrl.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/SpinBoxDelegate.h"
#include "Middle/Service/ReaCardSrv.h"
#include "Public/NetWork/Protocol/ContiMeas.h"
#include "Public/NetWork/TcpSocket.h"
#include "ui_MeasPageWgt.h"

MeasPageWgt::MeasPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::MeasPageWgt) {
  ui->setupUi(this);

  //[0] model
  m_dataModel = new QStandardItemModel(this);
  m_resultModel = new QStandardItemModel(this);
  m_statisModel = new QStandardItemModel(15, 3, this);

  m_statisModel->setHeaderData(0, Qt::Horizontal,
                               QString::fromLocal8Bit("平均值"));
  m_statisModel->setHeaderData(1, Qt::Horizontal,
                               QString::fromLocal8Bit("标准差"));
  m_statisModel->setHeaderData(2, Qt::Horizontal,
                               QString::fromLocal8Bit("变异系数"));

  m_statisModel->setHeaderData(0, Qt::Vertical, "C");
  m_statisModel->setHeaderData(1, Qt::Vertical, "T1");
  m_statisModel->setHeaderData(2, Qt::Vertical, "C/T1");
  m_statisModel->setHeaderData(3, Qt::Vertical, "T1/C");
  m_statisModel->setHeaderData(4, Qt::Vertical, "T2");
  m_statisModel->setHeaderData(5, Qt::Vertical, "C/T2");
  m_statisModel->setHeaderData(6, Qt::Vertical, "T2/C");
  m_statisModel->setHeaderData(7, Qt::Vertical, "T1/T2");
  m_statisModel->setHeaderData(8, Qt::Vertical, "T2/T1");
  m_statisModel->setHeaderData(9, Qt::Vertical, "T3");
  m_statisModel->setHeaderData(10, Qt::Vertical, "C/T3");
  m_statisModel->setHeaderData(11, Qt::Vertical, "T3/C");
  m_statisModel->setHeaderData(12, Qt::Vertical, "T1/T3");
  m_statisModel->setHeaderData(13, Qt::Vertical, "T3/T1");
  m_statisModel->setHeaderData(14, Qt::Vertical, "T2/T3");
  m_statisModel->setHeaderData(15, Qt::Vertical, "T3/T2");

  ui->tableViewData->horizontalHeader()->setSectionResizeMode(
      QHeaderView::ResizeToContents);
  ui->tableViewResult->horizontalHeader()->setSectionResizeMode(
      QHeaderView::ResizeToContents);
  ui->tableViewStatis->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  ui->tableViewData->setModel(m_dataModel);
  ui->tableViewResult->setModel(m_resultModel);
  ui->tableViewStatis->setModel(m_statisModel);

  ui->tableViewResult->setItemDelegate(new DoubleSpinBoxDelegate(7));
  ui->tableViewStatis->setItemDelegate(new DoubleSpinBoxDelegate(7));

  ui->tableViewResult->verticalHeader()->hide();

  //[1] network
  ui->lblNetSta->setStyleSheet("background-color:red");
  connect(&TcpSocket::instance(), &TcpSocket::stateChanged, this,
          &MeasPageWgt::stateChanged);
  connect(&TcpSocket::instance(), &TcpSocket::frameReady, this,
          &MeasPageWgt::frameReady);

  //[2] chart
  QChart *chart = new QChart();
  chart->setTitle(QString::fromLocal8Bit("原始数据"));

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

  auto *selectionModel = ui->tableViewData->selectionModel();
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &MeasPageWgt::onSelectModel);
  selectionModel = ui->tableViewResult->selectionModel();
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &MeasPageWgt::onSelectModel);
}

MeasPageWgt::~MeasPageWgt() { delete ui; }

void MeasPageWgt::showEvent(QShowEvent *e) {
  // ok
  QWidget::showEvent(e);
}

void MeasPageWgt::hideEvent(QHideEvent *e) {
  // ok
  QWidget::hideEvent(e);
}

void MeasPageWgt::stateChanged(QAbstractSocket::SocketState sta) {
  if (QAbstractSocket::ConnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:green");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器已连接"));
  } else if (QAbstractSocket::UnconnectedState == sta) {
    ui->lblNetSta->setStyleSheet("background-color:red");
    ui->lblNetSta->setText(QString::fromLocal8Bit("仪器未连接"));
  }
}

void MeasPageWgt::frameReady(Instruction instruction, QByteArray data) {
  if (instruction == Instruction::ContinuousMeasure) {
    auto chart = ui->chartView->chart();
    auto axisX = chart->axes(Qt::Horizontal).first();
    auto axisY = chart->axes(Qt::Vertical).first();

    m_testTimes++;

    QList<QStandardItem *> dataItems;
    std::vector<uint16_t> dataVect;

    //[1]
    ContiMeasRpy rpy;
    if (rpy.jsonFrom(data)) {
      QLineSeries *series = new QLineSeries(chart);
      for (int i = 0; i < rpy.m_data.size(); i += 2) {
        uint16_t yDat =
            ((uchar)rpy.m_data.at(i) << 8) + (uchar)rpy.m_data.at(i + 1);

        dataVect.push_back(yDat);

        series->append(i / 2, yDat);

        auto *item = new QStandardItem();
        item->setData(yDat, Qt::EditRole);
        dataItems.append(item);
      }
      m_dataVectVect.push_back(dataVect);

      chart->addSeries(series);
      series->attachAxis(axisX);
      series->attachAxis(axisY);

      m_seriesVect.push_back(series);

      QString showText =
          QString(QString::fromStdString("第%1次")).arg(m_testTimes);

      m_dataModel->appendRow(dataItems);
      m_dataModel->setHeaderData(m_dataModel->rowCount() - 1, Qt::Vertical,
                                 showText);

      const auto marker = chart->legend()->markers().back();
      marker->setLabel(showText);
      connect(marker, &QLegendMarker::clicked, this,
              &MeasPageWgt::handleMarkerClicked);

      //[2]
      const auto igPtr = ReaCardSrv::instance().itemGroup();
      QMap<PeakValuePo::PeakType, int> resultMap;
      for (int i = 0; i < igPtr->m_peakValuePtrVect.size(); i++) {
        auto peakPtr = igPtr->m_peakValuePtrVect.at(i);
        auto begin = dataVect.begin() + peakPtr->m_startPos;
        auto end = dataVect.begin() + peakPtr->m_endPos;

        std::vector<uint16_t> data{begin, end};
        if (igPtr->m_peakAlgor == ItemGroupPo::PCM_Area) {
          MeasAlgoSrv::areaMethod(data, peakPtr->m_number,
                                  resultMap[peakPtr->m_peakType]);
        } else {
          MeasAlgoSrv::meanMethod(data, peakPtr->m_number, peakPtr->m_defauPos,
                                  resultMap[peakPtr->m_peakType]);
        }
      }

      if (resultMap.size() >= 4) {
        QList<QStandardItem *> resultItems;

        double c = resultMap[PeakValuePo::PT_C];
        double t1 = resultMap[PeakValuePo::PT_T1];
        double t2 = resultMap[PeakValuePo::PT_T2];
        double t3 = resultMap[PeakValuePo::PT_T3] + 1;

        std::array<double, c_algoNum> rstArr;
        rstArr[0] = c;
        rstArr[1] = t1;
        rstArr[2] = c / t1;
        rstArr[3] = t1 / c;
        rstArr[4] = t2;
        rstArr[5] = c / t2;
        rstArr[6] = t2 / c;
        rstArr[7] = t1 / t2;
        rstArr[8] = t2 / t1;
        rstArr[9] = t3;
        rstArr[10] = c / t3;
        rstArr[11] = t3 / c;
        rstArr[12] = t1 / t3;
        rstArr[13] = t3 / t1;
        rstArr[14] = t2 / t3;
        rstArr[15] = t3 / t2;

        m_resultVectVect.push_back(rstArr);

        for (auto val : rstArr) {
          auto *item = new QStandardItem();
          item->setData(val, Qt::EditRole);
          resultItems.append(item);
        }
        m_resultModel->appendRow(resultItems);

        if (m_testTimes == 1) {
          m_resultModel->setHeaderData(0, Qt::Horizontal, "C");
          m_resultModel->setHeaderData(1, Qt::Horizontal, "T1");
          m_resultModel->setHeaderData(2, Qt::Horizontal, "C/T1");
          m_resultModel->setHeaderData(3, Qt::Horizontal, "T1/C");
          m_resultModel->setHeaderData(4, Qt::Horizontal, "T2");
          m_resultModel->setHeaderData(5, Qt::Horizontal, "C/T2");
          m_resultModel->setHeaderData(6, Qt::Horizontal, "T2/C");
          m_resultModel->setHeaderData(7, Qt::Horizontal, "T1/T2");
          m_resultModel->setHeaderData(8, Qt::Horizontal, "T2/T1");
          m_resultModel->setHeaderData(9, Qt::Horizontal, "T3");
          m_resultModel->setHeaderData(10, Qt::Horizontal, "C/T3");
          m_resultModel->setHeaderData(11, Qt::Horizontal, "T3/C");
          m_resultModel->setHeaderData(12, Qt::Horizontal, "T1/T3");
          m_resultModel->setHeaderData(13, Qt::Horizontal, "T3/T1");
          m_resultModel->setHeaderData(14, Qt::Horizontal, "T2/T3");
          m_resultModel->setHeaderData(15, Qt::Horizontal, "T3/T2");
        }
      }

      MainCtrl::instance().mainWin()->setEnabled(true);
    }
  }
}

void MeasPageWgt::on_btnStartMeasure_clicked() {
  if (!TcpSocket::instance().isConnection()) {
    int rst = QMessageBox::question(
        this, QString::fromLocal8Bit("警告"),
        QString::fromLocal8Bit("请先连接仪器，是否去连接仪器？"));
    if (rst == QMessageBox::Yes) {
      MainCtrl::instance().mainWin()->on_actionInstr_triggered();
    }
    return;
  }

  // ui->chartView->chart()->removeAllSeries();
  MainCtrl::instance().mainWin()->setEnabled(false);

  const auto igPtr = ReaCardSrv::instance().itemGroup();

  ContiMeasRqs rqs;
  rqs.m_count = igPtr->m_collectingPoints;
  rqs.m_times = 1;
  TcpSocket::instance().sendFrame(Instruction::ContinuousMeasure, rqs.toJson());
}

void MeasPageWgt::handleMarkerClicked() {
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

void MeasPageWgt::onSelectModel(const QItemSelection &selected,
                                const QItemSelection &deselected) {
  auto *selectionModel = qobject_cast<QItemSelectionModel *>(sender());

  if (selectionModel == ui->tableViewData->selectionModel()) {
    selectionModel = ui->tableViewResult->selectionModel();
  } else {
    selectionModel = ui->tableViewData->selectionModel();
  }

  disconnect(selectionModel, &QItemSelectionModel::selectionChanged, this,
             &MeasPageWgt::onSelectModel);
  for (QModelIndex index : selected.indexes()) {
    QItemSelection itemSelection;
    selectionModel->select(index, QItemSelectionModel::Select);
    // ui->tableViewResult->selectRow(index.row());
  }
  for (QModelIndex index : deselected.indexes()) {
    QItemSelection itemSelection;
    selectionModel->select(index, QItemSelectionModel::Deselect);
    // ui->tableViewResult->selectRow(index.row());
  }
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &MeasPageWgt::onSelectModel);
}

void MeasPageWgt::on_btnClear_clicked() {
  auto rst =
      QMessageBox::question(this, QString::fromLocal8Bit("询问"),
                            QString::fromLocal8Bit("是否清除全部测量结果？"));
  if (rst == QMessageBox::Yes) {
    m_testTimes = 0;
    m_seriesVect.clear();
    ui->chartView->chart()->removeAllSeries();
    while (m_dataModel->rowCount() > 0) {
      m_dataModel->removeRow(0);
      m_resultModel->removeRow(0);
    }
  }
}

void MeasPageWgt::on_btnCalcResult_clicked() {
  std::array<double, c_algoNum> arvArr{};
  std::array<double, c_algoNum> stddvtArr{};
  std::array<double, c_algoNum> cvArr{};

  for (int i = 0; i < c_algoNum; i++) {
    for (int j = 0; j < m_resultVectVect.size(); j++) {
      arvArr[i] += m_resultVectVect[j][i];
    }
    arvArr[i] /= m_resultVectVect.size();
  }

  for (int i = 0; i < c_algoNum; i++) {
    double val1 = 0;
    for (int j = 0; j < m_resultVectVect.size(); j++) {
      double val2 = arvArr[i] - m_resultVectVect[j][i];
      val1 += (val2 * val2);
    }
    stddvtArr[i] = std::sqrt(val1 / m_resultVectVect.size());
  }

  for (int i = 0; i < c_algoNum; i++) {
    cvArr[i] = stddvtArr[i] / arvArr[i];
  }

  for (int i = 0; i < c_algoNum; i++) {
    m_statisModel->setData(m_statisModel->index(i, 0), arvArr[i]);
    m_statisModel->setData(m_statisModel->index(i, 1), stddvtArr[i]);
    m_statisModel->setData(m_statisModel->index(i, 2), cvArr[i]);
  }
}

void MeasPageWgt::on_btnRemoveRow_clicked() {
  auto rst = QMessageBox::question(
      this, QString::fromLocal8Bit(""),
      QString::fromLocal8Bit("你真的要删除选中行数据吗?"));
  if (rst == QMessageBox::No) return;

  auto selIdxs = ui->tableViewData->selectionModel()->selectedIndexes();
  // 提取并去重所有选中的行号，按从大到小排序
  QSet<int> rowsSet;
  for (const auto &idx : selIdxs) {
    rowsSet.insert(idx.row());
  }
  QList<int> rows = rowsSet.values();
  std::sort(rows.begin(), rows.end(), std::greater<int>());  // 降序排列

  // 按逆序删除，避免行号变化影响
  for (auto row : rows) {
    // 确保行号有效
    if (row < 0 || row >= m_dataModel->rowCount()) continue;

    m_dataModel->removeRow(row);
    m_resultModel->removeRow(row);

    // 处理图表系列
    if (row < m_seriesVect.size()) {
      QChart *chart = ui->chartView->chart();
      QAbstractSeries *series = m_seriesVect.at(row);
      chart->removeSeries(series);
      delete series;  // 确保释放内存
      m_seriesVect.erase(m_seriesVect.begin() + row);
    }
  }
}
