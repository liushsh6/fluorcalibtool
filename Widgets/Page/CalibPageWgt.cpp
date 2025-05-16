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
#include "Database/Po/SampPo.h"
#include "Middle/Control/MainCtrl.h"
#include "Middle/Delegate/ComboBoxDelegate.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Delegate/NoEditDelegate.h"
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

  ui->splitter->setSizes({310, 1000});

  this->createDataGui();
}

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::showEvent(QShowEvent *e) {
  ReaCardSrv::instance().initItemData();

  // 1.项目组数据
  auto igPtr = ReaCardSrv::instance().itemGroup();
  auto itemMap = ReaCardSrv::instance().itemPtrMap();

  ui->toolBox->blockSignals(true);
  m_sampleModel->blockSignals(true);

  // 2.样本数据
  int i = 0;
  for (auto sampType : igPtr->m_sampTypePtrVect) {
    m_sampleModel->setData(m_sampleModel->index(i, 0), sampType->m_sampType,
                           Qt::EditRole);
    m_sampleModel->setData(m_sampleModel->index(i, 0),
                           QVariant::fromValue(sampType->m_id), Qt::UserRole);
    ui->listViewSamp->setRowHidden(i, sampType->m_isDelete);
    i++;
  }
  if (m_sampleModel->rowCount() > 0) {
    QModelIndex index = m_sampleModel->index(0, 0);
    ui->listViewSamp->selectionModel()->select(
        QItemSelection(index, index),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
  }

  // 3.控制界面显示
  for (auto key : itemMap.keys()) {
    while (m_calibModel->rowCount() < 5) {
      on_btnAddRow_clicked();
    }

    if (!itemMap[key]->m_isDelete) {
      auto &itemWgt = m_itemWgtMap[key];
      ui->toolBox->addItem(itemWgt.m_toolWgt, itemWgt.m_name);
      ui->stackedWidget->addWidget(itemWgt.m_graphWgt);
      ui->cbbVerifyItemSel->addItem(itemWgt.m_name, key);

      itemWgt.m_toolWgt->setItemPtr(itemMap[key]);
      itemWgt.m_graphWgt->setItemPtr(itemMap[key]);
    } else {
      for (int row = 0; row < m_calibModel->rowCount(); row++) {
        m_calibModel->setData(m_calibModel->index(row, 0), 0);
        m_calibModel->setData(m_calibModel->index(row, 1), 0);
      }
    }
  }

  this->updataSampData(ItemPo::IT_T1, igPtr->m_sampTypePtrVect.first()->m_id);

  ui->toolBox->blockSignals(false);
  m_sampleModel->blockSignals(false);

#if 0

  SampTypePo po;

  // (*igPtr).m_itemPtrVect.first()->m_calibDataPtrVect.clear();

  LOG_DEBUG << (*igPtr).m_name << (*igPtr).m_itemPtrVect.size()
            << (*igPtr).m_peakValuePtrVect.size();

  QByteArray byteArr;

  QBuffer buffer1(&byteArr);
  buffer1.open(QIODevice::WriteOnly);
  QDataStream in(&buffer1);
  in.setVersion(QDataStream::Qt_4_6);
  in << *igPtr;
  buffer1.close();

  int len0 = byteArr.size();
  QByteArray data = qCompress(byteArr, 9);
  int len1 = data.size();
  data.prepend(QByteArray::number(data.size()));
  int len2 = data.size();

  LOG_DEBUG << len0 << len1 << len2 << data.toHex();

  QBuffer buffer2(&byteArr);
  buffer2.open(QIODevice::ReadOnly);
  QDataStream out(&buffer2);
  out.setVersion(QDataStream::Qt_4_6);
  out >> po;
  buffer2.close();

  LOG_DEBUG << po.m_name << po.m_itemPtrVect.size()
            << po.m_peakValuePtrVect.size();
#endif

  QWidget::showEvent(e);
}

void CalibPageWgt::hideEvent(QHideEvent *e) {
  // updateViewToModel();

  ui->toolBox->blockSignals(true);

  while (ui->toolBox->count() > 0) {
    ui->toolBox->removeItem(0);
    ui->stackedWidget->removeWidget(0);
    ui->cbbVerifyItemSel->removeItem(0);
  }

  ui->toolBox->blockSignals(false);

  QWidget::hideEvent(e);
}

void CalibPageWgt::createDataGui() {
  while (ui->toolBox->count() > 0) {
    ui->toolBox->removeItem(0);
  }

  m_sampleItems = {
      {SampTypePo::WholeBlood, tr("全血")},
      {SampTypePo::Serum, tr("血清")},
      {SampTypePo::Plasma, tr("血浆")},
      {SampTypePo::Hair, tr("毛发")},
      {SampTypePo::Urine, tr("尿液")},
      {SampTypePo::Feces, tr("粪便")},
      {SampTypePo::CerebrospinalFluid, tr("脑脊液")},
      {SampTypePo::JointFluid, tr("关节液")},
      {SampTypePo::Tears, tr("泪液")},
      {SampTypePo::Semen, tr("精液")},
      {SampTypePo::ProstateFluid, tr("前列腺液")},
      {SampTypePo::VaginalSecretions, tr("阴道分泌物")},
      {SampTypePo::Sputum, tr("痰液")},
      {SampTypePo::Saliva, tr("唾液")},
      {SampTypePo::SerosalFluid, tr("浆膜腔积液")},
      {SampTypePo::Others, tr("其他")},
      {SampTypePo::Cat, tr("猫")},
      {SampTypePo::Dog, tr("狗")},
  };

  m_itemWgtMap = {
      {ItemPo::IT_T1,
       {tr("项目T1"), new ItemEditWgt(), new ItemGraphWgt(tr("项目T1"))}},
      {ItemPo::IT_T2,
       {tr("项目T2"), new ItemEditWgt(), new ItemGraphWgt(tr("项目T2"))}},
      {ItemPo::IT_T3,
       {tr("项目T3"), new ItemEditWgt(), new ItemGraphWgt(tr("项目T3"))}},
  };

  for (auto itemWgt : m_itemWgtMap.values()) {
    connect(itemWgt.m_toolWgt, &ItemEditWgt::decimalsChange, this,
            &CalibPageWgt::decimalChanged);
  }

  // [0]
  ui->cbbCalibType->addItem(
      tr("4点非线性逻辑法"),
      static_cast<char>(ECalibrateMethod::FourPointLogic));
  ui->cbbCalibType->addItem(
      tr("5点非线性逻辑法"),
      static_cast<char>(ECalibrateMethod::FivePointLogic));
  ui->cbbCalibType->addItem(tr("5点非线性指数法"),
                            static_cast<char>(ECalibrateMethod::FivePointExp));
  ui->cbbCalibType->addItem(tr("5点非线性多项式法"),
                            static_cast<char>(ECalibrateMethod::FivePointPoly));

  //[1]
  m_calibModel = new QStandardItemModel(0, 4, this);
  m_calibModel->setHeaderData(0, Qt::Horizontal, tr("T1溶度"));
  m_calibModel->setHeaderData(1, Qt::Horizontal, tr("T1反应度"));
  m_calibModel->setHeaderData(2, Qt::Horizontal, tr("计算溶度"));
  m_calibModel->setHeaderData(3, Qt::Horizontal, tr("偏差"));

  ui->tableViewCalib->setItemDelegateForColumn(0, new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setItemDelegateForColumn(1, new DoubleSpinBoxDelegate());
  ui->tableViewCalib->setItemDelegateForColumn(2, new NoEditDelegate());
  ui->tableViewCalib->setItemDelegateForColumn(3, new NoEditDelegate());

  ui->tableViewCalib->setModel(m_calibModel);
  ui->tableViewCalib->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  // [2]
  m_sampleModel = new QStandardItemModel(3, 1, this);

  QHash<QVariant, QString> items;
  for (auto key : m_sampleItems.keys()) {
    items.insert(key, m_sampleItems[key]);
  }
  auto *listDeleg = new ComboBoxDelegate(items);
  // ui->listView->setItemDelegateForColumn(0, listDeleg);
  // ui->listView->setModel(m_sampleModel);

  ui->listViewSamp->setItemDelegateForColumn(0, listDeleg);
  ui->listViewSamp->setModel(m_sampleModel);

  connect(ui->listViewSamp->selectionModel(),
          &QItemSelectionModel::currentRowChanged, this,
          [=](const QModelIndex &current, const QModelIndex &previous) {
            Q_UNUSED(previous)
            auto ItemType = (ItemPo::ItemType)ui->toolBox->currentIndex();
            auto sIndex = m_sampleModel->data(current, Qt::UserRole).toInt();
            this->updataSampData(ItemType, sIndex);
            // ui->listView->update();
          });
  connect(ui->toolBox, &QToolBox::currentChanged, this, [=](int index) {
    auto ItemType = (ItemPo::ItemType)index;
    auto idxList = ui->listViewSamp->selectionModel()->selectedIndexes();
    if (idxList.size() > 0) {
      auto model = idxList.first().model();
      auto sIndex = model->data(model->index(0, 0), Qt::UserRole).toInt();
      this->updataSampData(ItemType, sIndex);
    }
  });
  connect(m_sampleModel, &QStandardItemModel::dataChanged, this,
          [=](const QModelIndex &topLeft, const QModelIndex &bottomRight,
              const QVector<int> &roles) {
            Q_UNUSED(bottomRight)
            auto sTypeMap = ReaCardSrv::instance().sampTypePtrMap();
            if (roles.size() >= 2) {
              auto sId = m_sampleModel->data(topLeft, Qt::UserRole).toInt();
              sTypeMap[sId]->m_sampType = (SampTypePo::SampType)m_sampleModel
                                              ->data(topLeft, Qt::EditRole)
                                              .toInt();
              LOG_DEBUG << topLeft << bottomRight << roles
                        << sTypeMap[sId]->m_sampType;
            }
          });

  //[1]
  m_verifyModel = new QStandardItemModel(5, 2, this);
  m_verifyModel->setHeaderData(0, Qt::Horizontal, tr("溶度"));
  m_verifyModel->setHeaderData(1, Qt::Horizontal, tr("反应度"));

  ui->tableViewVerify->setItemDelegateForColumn(0, new DoubleSpinBoxDelegate);
  ui->tableViewVerify->setItemDelegateForColumn(1, new DoubleSpinBoxDelegate);
  ui->tableViewVerify->setModel(m_verifyModel);
  ui->tableViewVerify->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  on_btnClear_clicked();

  connect(ui->toolBox, &QToolBox::currentChanged, ui->stackedWidget,
          &QStackedWidget::setCurrentIndex);
}

void CalibPageWgt::updateViewToModel() {
  auto igPtr = ReaCardSrv::instance().itemGroup();
  auto itemMap = ReaCardSrv::instance().itemPtrMap();

  // igPtr->m_calibMethon =
  //     (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();

  for (auto key : itemMap.keys()) {
    if (!itemMap[key]->m_isDelete) {
      m_itemWgtMap[key].m_toolWgt->saveItem();
      m_itemWgtMap[key].m_graphWgt->saveItem();

      auto col = int(itemMap[key]->m_itemType) * 2;
      // itemMap[key]->m_calibDataPtrVect.clear();
      for (int row = 0; row < m_calibModel->rowCount(); row++) {
        CalibDataPtr calibPtr(new CalibDataPo);
        calibPtr->m_density =
            m_calibModel->data(m_calibModel->index(row, col)).toDouble();
        calibPtr->m_reaction =
            m_calibModel->data(m_calibModel->index(row, col + 1)).toDouble();
        // calibPtr->m_itemPtr = itemMap[key];

        // itemMap[key]->m_calibDataPtrVect << calibPtr;
      }
    }
  }
}

void CalibPageWgt::updataSampData(ItemPo::ItemType itemType, long sampIndex) {
  auto sampMap = ReaCardSrv::instance().sampPtrMap();
  auto sampPtr = sampMap[{sampIndex, itemType}];

  for (int row = 0; row < sampPtr->m_calibDataPtrVect.size(); row++) {
    m_calibModel->setData(m_calibModel->index(row, 0),
                          sampPtr->m_calibDataPtrVect.at(row)->m_density);
    m_calibModel->setData(m_calibModel->index(row, 1),
                          sampPtr->m_calibDataPtrVect.at(row)->m_reaction);
  }

  auto cbbIdx = ui->cbbCalibType->findData((int)sampPtr->m_calibMethon);
  ui->cbbCalibType->setCurrentIndex(cbbIdx);
}

// void CalibPageWgt::sampDataShow(SamplePtrVect vect,
//                                 SampTypePo::SampleType sType) {
//   for (auto samp : vect) {
//     if (samp->m_sampleType == sType) {
//       // 定标数据
//       for (int row = 0; row < samp->m_calibDataPtrVect.size(); row++) {
//         m_calibModel->setData(m_calibModel->index(row, 0),
//                               samp->m_calibDataPtrVect.at(row)->m_density);
//         m_calibModel->setData(m_calibModel->index(row, 1),
//                               samp->m_calibDataPtrVect.at(row)->m_reaction);
//       }

//       ui->cbbCalibType->findData((int)samp->m_calibMethon);
//       break;
//     }
//   }
// }

void CalibPageWgt::decimalChanged(int dec) {
#if 0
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
#endif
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
#if 0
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
#endif

void CalibPageWgt::on_btnCalcCalibCurve_clicked() {
  auto calibType =
      (ECalibrateMethod)ui->cbbCalibType->currentData().value<char>();

  QMap<ItemPo::ItemType, std::vector<std::pair<double, double>>> rcPairVect;
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    auto c1 = m_calibModel->data(m_calibModel->index(i, 0)).toDouble();
    auto c2 = m_calibModel->data(m_calibModel->index(i, 1)).toDouble();
    rcPairVect[ItemPo::IT_T1].push_back({c2, c1});
  }

  auto itMap = ReaCardSrv::instance().itemPtrMap();
  auto itemPtr = itMap[(ItemPo::ItemType)ui->toolBox->currentIndex()];

  auto calPtr = CalAlgoAgent::instance().create(calibType);
  if (calPtr->init(rcPairVect[itemPtr->m_itemType])) {
    auto *graphWgt = m_itemWgtMap[itemPtr->m_itemType].m_graphWgt;

    graphWgt->setText(calibType, calPtr->paramVect());
    graphWgt->setGraph(calibType, rcPairVect[itemPtr->m_itemType],
                       calPtr->paramVect());
  }

  double max_second = rcPairVect[itemPtr->m_itemType][0].second;
  double min_second = rcPairVect[itemPtr->m_itemType][0].second;
  for (const auto &p : rcPairVect[itemPtr->m_itemType]) {
    if (p.second > max_second) {
      max_second = p.second;
    } else if (p.second < min_second) {
      min_second = p.second;
    }
  }

  m_itemWgtMap[itemPtr->m_itemType].m_toolWgt->setLineRange(min_second,
                                                            max_second);

#if 0

  auto itMap = ReaCardSrv::instance().itemPtrMap();
  if (!itMap.contains(ItemPo::IT_T1) || !itMap.contains(ItemPo::IT_T2) ||
      !itMap.contains(ItemPo::IT_T3))
    return;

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

    if (c1 == 0 || (c3 == 0 && !itMap.value(ItemPo::IT_T2)->m_isDelete) ||
        (c5 == 0 && !itMap.value(ItemPo::IT_T2)->m_isDelete)) {
      QMessageBox::warning(this, tr("警告"), tr("溶度不能为0"));
      return;
    }

    rcPairVect[ItemPo::IT_T1].push_back({c2, c1});
    rcPairVect[ItemPo::IT_T2].push_back({c4, c3});
    rcPairVect[ItemPo::IT_T3].push_back({c6, c5});
  }

  for (auto itemPtr : itMap) {
    if (!itemPtr->m_isDelete) {
      auto calPtr = CalAlgoAgent::instance().create(calibType);
      if (calPtr->init(rcPairVect[itemPtr->m_itemType])) {
        auto *graphWgt = m_itemWgtMap[itemPtr->m_itemType].m_graphWgt;

        graphWgt->setText(calibType, calPtr->paramVect());
        graphWgt->setGraph(calibType, rcPairVect[itemPtr->m_itemType],
                           calPtr->paramVect());
      }

      double max_second = rcPairVect[itemPtr->m_itemType][0].second;
      double min_second = rcPairVect[itemPtr->m_itemType][0].second;
      for (const auto &p : rcPairVect[itemPtr->m_itemType]) {
        if (p.second > max_second) {
          max_second = p.second;
        } else if (p.second < min_second) {
          min_second = p.second;
        }
      }

      m_itemWgtMap[itemPtr->m_itemType].m_toolWgt->setLineRange(min_second,
                                                                max_second);
    }
  }
#endif
}

void CalibPageWgt::on_btnAddRow_clicked() {
  QList<QStandardItem *> colItemList;
  for (int i = 0; i < 4; i++) {
    QStandardItem *item = new QStandardItem();
    item->setData(0, Qt::EditRole);
    colItemList << item;
  }
  m_calibModel->appendRow(colItemList);
  ui->btnDelRow->setEnabled(true);
}

void CalibPageWgt::on_btnDelRow_clicked() {
#if 0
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
#endif
}

void CalibPageWgt::on_btnSave_clicked() {
  auto igPtr = ReaCardSrv::instance().itemGroup();
  auto itemMap = ReaCardSrv::instance().itemPtrMap();

  // 删除全部旧定标数据
  CalibDataPtrVect calibDataPtrVect;
  for (const auto &itemPtr : igPtr->m_itemPtrVect) {
    // calibDataPtrVect.append(itemPtr->m_calibDataPtrVect);
    // itemPtr->m_calibDataPtrVect.clear();
  }
  qx::dao::delete_by_id(calibDataPtrVect);

  // igPtr->m_calibMethon =
  //     (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();

  for (auto key : itemMap.keys()) {
    if (!itemMap[key]->m_isDelete) {
      m_itemWgtMap[key].m_toolWgt->saveItem();
      m_itemWgtMap[key].m_graphWgt->saveItem();

      auto col = int(itemMap[key]->m_itemType) * 2;
      // itemMap[key]->m_calibDataPtrVect.clear();
      for (int row = 0; row < m_calibModel->rowCount(); row++) {
        CalibDataPtr calibPtr(new CalibDataPo);
        calibPtr->m_density =
            m_calibModel->data(m_calibModel->index(row, col)).toDouble();
        calibPtr->m_reaction =
            m_calibModel->data(m_calibModel->index(row, col + 1)).toDouble();
        // calibPtr->m_itemPtr = itemMap[key];

        // itemMap[key]->m_calibDataPtrVect << calibPtr;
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
#if 0
  auto itemType = (ItemPo::ItemType)ui->cbbVerifyItemSel->currentData().toInt();
  auto method = (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();
  auto calPtr = CalAlgoAgent::instance().create(method);
  if (calPtr->init(m_itemWgtMap[itemType].m_graphWgt->paramsVect())) {
    for (int i = 0; i < m_verifyModel->rowCount(); i++) {
      double y = 0;
      double x = m_verifyModel->data(m_verifyModel->index(i, 1)).toDouble();
      if (x == 0) continue;

      double min, max;
      m_itemWgtMap[itemType].m_toolWgt->getLineRange(min, max);
      if (calPtr->calcC(x, y, min, max)) {
        m_verifyModel->setData(m_verifyModel->index(i, 0), y);
      }
    }
  }
#endif
}

void CalibPageWgt::on_btnCalcAbs_clicked() {
#if 0
  auto itemType = (ItemPo::ItemType)ui->cbbVerifyItemSel->currentData().toInt();
  auto method = (ECalibrateMethod)ui->cbbCalibType->currentData().toInt();
  auto calPtr = CalAlgoAgent::instance().create(method);

  if (calPtr->init(m_itemWgtMap[itemType].m_graphWgt->paramsVect())) {
    for (int i = 0; i < m_verifyModel->rowCount(); i++) {
      double x = 0;
      double y = m_verifyModel->data(m_verifyModel->index(i, 0)).toDouble();
      if (y == 0) continue;

      if (calPtr->calcR(y, x)) {
        m_verifyModel->setData(m_verifyModel->index(i, 1), x);
      }
    }
  }
#endif
}

void CalibPageWgt::on_btnSampDel_clicked() {
  if (m_sampleModel->rowCount() <= 1) return;

  auto igPtr = ReaCardSrv::instance().itemGroup();
  auto sTypeMap = ReaCardSrv::instance().sampTypePtrMap();

  int sum = 0;
  for (auto val : sTypeMap) {
    sum += val->m_isDelete;
  }
  if (sum >= 2) return;

  if (m_sampleModel->rowCount() != sTypeMap.count()) {
    QMessageBox::warning(this, tr(""), tr("数据库数据有误！请重新打开软件"));
    return;
  }

  auto idxList = ui->listViewSamp->selectionModel()->selectedIndexes();
  if (idxList.size() > 0) {
    auto row = idxList.first().row();
    auto idx = m_sampleModel->index(row, 0);
    auto sId = m_sampleModel->data(idx, Qt::UserRole).toInt();

    sTypeMap[sId]->m_isDelete = true;
    ui->listViewSamp->setRowHidden(row, true);
  }

  if (m_sampleModel->rowCount() > 0) {
    for (int i = 0; i < m_sampleModel->rowCount(); i++) {
      if (!ui->listViewSamp->isRowHidden(i)) {
        QModelIndex idx0 = m_sampleModel->index(i, 0);
        ui->listViewSamp->selectionModel()->setCurrentIndex(
            idx0,
            QItemSelectionModel::SelectCurrent | QItemSelectionModel::Rows);
      }
    }
  }
}

void CalibPageWgt::on_btnSampAdd_clicked() {
  auto igPtr = ReaCardSrv::instance().itemGroup();
  auto sTypeMap = ReaCardSrv::instance().sampTypePtrMap();

  if (m_sampleModel->rowCount() != sTypeMap.count()) {
    QMessageBox::warning(this, tr(""), tr("数据库数据有误！请重新打开软件"));
    return;
  }

  for (int i = 0; i < m_sampleModel->rowCount(); i++) {
    if (ui->listViewSamp->isRowHidden(i)) {
      auto idx = m_sampleModel->index(i, 0);
      auto sId = m_sampleModel->data(idx, Qt::UserRole).toInt();

      sTypeMap[sId]->m_isDelete = false;
      ui->listViewSamp->setRowHidden(i, false);
      break;
    }
  }
}

void CalibPageWgt::on_cbbCalibType_currentIndexChanged(int index) {
  auto data = (ECalibrateMethod)ui->cbbCalibType->itemData(index).toInt();
}
