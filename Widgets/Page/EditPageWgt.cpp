#include "EditPageWgt.h"

#include <QChartView>
#include <QGraphicsPixmapItem>
#include <QGraphicsProxyWidget>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMessageBox>
#include <QSplineSeries>
#include <QStandardItemModel>
#include <QTableWidget>

#include "Middle/Service/DataSrv.h"
#include "Widgets/Reagent/ItemEditWgt.h"
#include "ui_EditPageWgt.h"

EditPageWgt::EditPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::EditPageWgt) {
  ui->setupUi(this);

  m_subItemWgtVect.append(new ItemEditWgt());
  m_subItemWgtVect.append(new ItemEditWgt());
  m_subItemWgtVect.append(new ItemEditWgt());

  // ui->tabWidget->addTab(m_subItemWgtVect[0], tr("T1"));
  // ui->tabWidget->addTab(m_subItemWgtVect[1], tr("T2"));
  // ui->tabWidget->addTab(m_subItemWgtVect[2], tr("T3"));

  this->bindUiToItem();
}

EditPageWgt::~EditPageWgt() { delete ui; }

void EditPageWgt::showEvent(QShowEvent *e) {
  ItemPtr ptr = DataSrv::instance().itemPtr();

  loadItemToUi(ptr);

  const auto &subs = ptr->m_subItemPtrVect;
  ui->cbbSubItemSize->setCurrentIndex(subs.size() - 1);
  on_cbbSubItemSize_currentIndexChanged(subs.size() - 1);
  for (int i = 0; i < m_subItemWgtVect.size() && i < subs.size(); ++i) {
    m_subItemWgtVect[i]->setSubItemPtr(subs.at(i));
  }

  QWidget::showEvent(e);
}

void EditPageWgt::bindUiToItem() {
  auto ptrGetter = []() { return DataSrv::instance().itemPtr(); };

  auto bindText = [this, ptrGetter](QLineEdit *le, QString ItemPo::*member) {
    connect(
        le, &QLineEdit::textChanged, this,
        [ptrGetter, member](const QString &v) {
          if (auto p = ptrGetter()) p.data()->*member = v;
        },
        Qt::UniqueConnection);
  };

  auto bindUInt = [this, ptrGetter](QSpinBox *sb, quint32 ItemPo::*member) {
    connect(
        sb, qOverload<int>(&QSpinBox::valueChanged), this,
        [ptrGetter, member](int v) {
          if (auto p = ptrGetter()) p.data()->*member = static_cast<quint32>(v);
        },
        Qt::UniqueConnection);
  };

  auto bindBool = [this, ptrGetter](QCheckBox *ck, bool ItemPo::*member) {
    connect(
        ck, &QCheckBox::toggled, this,
        [ptrGetter, member](bool b) {
          if (auto p = ptrGetter()) p.data()->*member = b;
        },
        Qt::UniqueConnection);
  };

  auto bindDate = [this, ptrGetter](QDateEdit *de, QDate ItemPo::*member) {
    connect(
        de, &QDateEdit::dateChanged, this,
        [ptrGetter, member](const QDate &d) {
          if (auto p = ptrGetter()) p.data()->*member = d;
        },
        Qt::UniqueConnection);
  };

  connect(
      ui->cbbDevType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [ptrGetter](int idx) {
        if (auto p = ptrGetter())
          p->m_deviceType = static_cast<DeviceType>(idx);
      },
      Qt::UniqueConnection);
  bindText(ui->letCode, &ItemPo::m_code);
  bindText(ui->letName, &ItemPo::m_name);
  bindText(ui->letBatch, &ItemPo::m_batchNumber);
  bindUInt(ui->sbxSerial, &ItemPo::m_serialNumber);
  bindDate(ui->detExpire, &ItemPo::m_expiration);
  bindUInt(ui->sbxColle, &ItemPo::m_collectingPoints);

  connect(
      ui->cbbPeakType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [ptrGetter](int idx) {
        if (auto p = ptrGetter()) p->m_peakAlgor = static_cast<PeakAlgor>(idx);
      },
      Qt::UniqueConnection);
  bindUInt(ui->sbxHatch, &ItemPo::m_incubationTime);
  bindBool(ui->cbxIsRmBottom, &ItemPo::m_isRemoveBase);

  bindBool(ui->cbxIsTop, &ItemPo::m_isToTop);
  bindUInt(ui->sbxTopThreshold, &ItemPo::m_topThreshold);
  bindBool(ui->cbxIsBootom, &ItemPo::m_isToBottom);
  bindUInt(ui->sbxBottomThreshold, &ItemPo::m_bottomThreshold);
  connect(
      ui->cbbPeakType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [ptrGetter](int idx) {
        if (auto p = ptrGetter()) p->m_topPeakType = static_cast<PeakType>(idx);
      },
      Qt::UniqueConnection);
  connect(
      ui->cbbPeakType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [ptrGetter](int idx) {
        if (auto p = ptrGetter())
          p->m_bottomPeakType = static_cast<PeakType>(idx);
      },
      Qt::UniqueConnection);
}

void EditPageWgt::loadItemToUi(const ItemPtr &p) {
  QSignalBlocker blocker(this);

  ui->cbbDevType->setCurrentIndex(static_cast<int>(p->m_deviceType));
  ui->letCode->setText(p->m_code);
  ui->letName->setText(p->m_name);
  ui->letBatch->setText(p->m_batchNumber);
  ui->sbxSerial->setValue(static_cast<int>(p->m_serialNumber));
  ui->detExpire->setDate(p->m_expiration);
  ui->sbxColle->setValue(p->m_collectingPoints);

  ui->cbbPeakType->setCurrentIndex(static_cast<int>(p->m_peakAlgor));
  ui->sbxHatch->setValue(static_cast<int>(p->m_incubationTime));
  ui->cbxIsRmBottom->setChecked(p->m_isRemoveBase);

  ui->cbxIsTop->setChecked(p->m_isToTop);
  ui->sbxTopThreshold->setValue(static_cast<int>(p->m_topThreshold));
  ui->cbbTopType->setCurrentIndex(static_cast<int>(p->m_topPeakType));
  ui->cbxIsBootom->setChecked(p->m_isToBottom);
  ui->sbxBottomThreshold->setValue(static_cast<int>(p->m_bottomThreshold));
  ui->cbbBottomType->setCurrentIndex(static_cast<int>(p->m_bottomPeakType));
}

void EditPageWgt::on_cbbSubItemSize_currentIndexChanged(int index) {
  ui->tabWidget->clear();
  for (int i = 0; i < (index + 1); i++) {
    ui->tabWidget->addTab(m_subItemWgtVect.at(i), QString("T%1").arg(i + 1));
  }
}

void EditPageWgt::on_cbxIsTop_checkStateChanged(const Qt::CheckState &arg1) {
  ui->cbbTopType->setEnabled(arg1);
  ui->sbxTopThreshold->setEnabled(arg1);
}

void EditPageWgt::on_cbxIsBootom_checkStateChanged(const Qt::CheckState &arg1) {
  ui->cbbBottomType->setEnabled(arg1);
  ui->sbxBottomThreshold->setEnabled(arg1);
}
