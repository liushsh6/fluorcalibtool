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
  ui->splitter->setSizes({310, 1000});

  this->createDataGui();
}

EditPageWgt::~EditPageWgt() { delete ui; }

void EditPageWgt::showEvent(QShowEvent *e) {
  auto igPtr = ReaCardSrv::instance().itemGroup();

  LOG_INFO << "peak size:" << igPtr->m_peakValuePtrVect.size();

  m_initializing = true;

  // [1]
  ui->cbbDevType->setCurrentIndex(igPtr->m_deviceType);
  ui->letBatch->setText(igPtr->m_batchNumber);
  ui->sbxSerial->setValue(igPtr->m_serialNumber);
  ui->detExpire->setDate(igPtr->m_expiration);
  ui->letCode->setText(igPtr->m_code);
  ui->letName->setText(igPtr->m_name);
  ui->sbxColle->setValue(igPtr->m_collectingPoints);

  // [2]
  // auto stIdx = ui->cbbSampType->findData(igPtr->m_sampleType);
  // ui->cbbSampType->setCurrentIndex(stIdx);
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
    ui->tableView->setRowHidden(peakPtr->m_peakType, peakPtr->m_isDelete);
  }
  m_cardTypeBtns->blockSignals(false);

  m_initializing = false;

  QWidget::showEvent(e);
}

void EditPageWgt::hideEvent(QHideEvent *e) {
  updateViewToModel();
  QWidget::hideEvent(e);
}

void EditPageWgt::createDataGui() {
  QRegExp rx("^[A-Za-z0-9_-]+$");
  ui->letBatch->setValidator(new QRegExpValidator(rx, this));
  ui->letCode->setValidator(new QRegExpValidator(rx, this));
  ui->letName->setValidator(new QRegExpValidator(rx, this));

  //[0]
  m_peakModel = new QStandardItemModel(4, 3, this);
  m_peakModel->setHeaderData(0, Qt::Vertical, QString("C"));
  m_peakModel->setHeaderData(1, Qt::Vertical, QString("T1"));
  m_peakModel->setHeaderData(2, Qt::Vertical, QString("T2"));
  m_peakModel->setHeaderData(3, Qt::Vertical, QString("T3"));

  m_peakModel->setHeaderData(0, Qt::Vertical, PeakValuePo::PT_C, Qt::UserRole);
  m_peakModel->setHeaderData(1, Qt::Vertical, PeakValuePo::PT_T1, Qt::UserRole);
  m_peakModel->setHeaderData(2, Qt::Vertical, PeakValuePo::PT_T2, Qt::UserRole);
  m_peakModel->setHeaderData(3, Qt::Vertical, PeakValuePo::PT_T3, Qt::UserRole);

  m_peakModel->setHeaderData(0, Qt::Horizontal, tr("起始"));
  m_peakModel->setHeaderData(1, Qt::Horizontal, tr("结束"));
  m_peakModel->setHeaderData(2, Qt::Horizontal, tr("取值数"));

  ui->tableView->setModel(m_peakModel);
  ui->tableView->setItemDelegate(new SpinBoxDelegate());
  ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

  ui->tableView->hideColumn(3);

  // [2]
  ui->cbbPeakType->addItem(tr("峰值法"), ItemGroupPo::PCM_Area);
  ui->cbbPeakType->addItem(tr("均值法"), ItemGroupPo::PCM_Mean);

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

  // 值改变
  connect(ui->cbbDevType, QOverload<int>::of(&QComboBox::currentIndexChanged),
          this, &EditPageWgt::valueChange);
  connect(ui->letBatch, &QLineEdit::textChanged, this,
          &EditPageWgt::valueChange);
  connect(ui->sbxSerial, QOverload<int>::of(&QSpinBox::valueChanged), this,
          &EditPageWgt::valueChange);
  connect(ui->detExpire, &QDateEdit::timeChanged, this,
          &EditPageWgt::valueChange);
  connect(ui->letCode, &QLineEdit::textChanged, this,
          &EditPageWgt::valueChange);
  connect(ui->letName, &QLineEdit::textChanged, this,
          &EditPageWgt::valueChange);
  connect(ui->sbxColle, QOverload<int>::of(&QSpinBox::valueChanged), this,
          &EditPageWgt::valueChange);

  connect(ui->cbbPeakType, QOverload<int>::of(&QComboBox::currentIndexChanged),
          this, &EditPageWgt::valueChange);
  connect(ui->sbxHatch, QOverload<int>::of(&QSpinBox::valueChanged), this,
          &EditPageWgt::valueChange);
  connect(ui->cbxIsRmBottom, &QCheckBox::toggled, this,
          &EditPageWgt::valueChange);
  connect(ui->cbxIsTop, &QCheckBox::toggled, this, &EditPageWgt::valueChange);
  connect(ui->cbxIsBootom, &QCheckBox::toggled, this,
          &EditPageWgt::valueChange);
  connect(ui->cbbTopType, QOverload<int>::of(&QComboBox::currentIndexChanged),
          this, &EditPageWgt::valueChange);
  connect(ui->cbbBottomType,
          QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          &EditPageWgt::valueChange);
  connect(ui->sbxBottomThreshold, QOverload<int>::of(&QSpinBox::valueChanged),
          this, &EditPageWgt::valueChange);
  connect(ui->sbxTopThreshold, QOverload<int>::of(&QSpinBox::valueChanged),
          this, &EditPageWgt::valueChange);

  connect(m_cardTypeBtns,
          QOverload<QAbstractButton *, bool>::of(&QButtonGroup::buttonToggled),
          this, &EditPageWgt::valueChange);

  auto modelChangefunc = [=](const QModelIndex &, const QModelIndex &,
                             const QVector<int> &roles) {
    for (auto role : roles) {
      if (role == Qt::EditRole) {
        this->valueChange();
      }
    }
  };
  connect(m_peakModel, &QStandardItemModel::dataChanged, this, modelChangefunc);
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
  // igPtr->m_sampleType =
  //     (ItemGroupPo::SampleType)ui->cbbSampType->currentData().toInt();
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

  auto mainWgt = MainCtrl::instance().mainWin();
  mainWgt->setSideBarText(MainWindow::SB_Edit, tr("编辑"));
}

void EditPageWgt::valueChange() {
  if (m_initializing) return;

  auto mainWgt = MainCtrl::instance().mainWin();
  mainWgt->setSideBarText(MainWindow::SB_Edit, tr(" 编辑*"));
}
