#include "ItemPageWgt.h"

#include <QMessageBox>
#include <QProxyStyle>
#include <QScopedValueRollback>
#include <QStandardItemModel>
#include <algorithm>

#include "database/po/FittingPo.h"
#include "database/po/CalibrationBindingPo.h"
#include "widgets/dialog/BindingMatrixDlg.hpp"
#include "database/po/ItemPo.h"
#include "database/po/RangePo.h"
#include "database/po/SampTypePo.h"
#include "database/show/PoEnumMappings.h"
#include "middle/delegate/ComboBoxDelegate.h"
#include "middle/delegate/SpinBoxDelegate.h"
#include "middle/service/DataSrv.h"
#include "ui_ItemPageWgt.h"
#include "widgets/widget/SubItemWgt.h"

#include "public/widgets/RoundedItemDelegate.hpp"

ItemPageWgt::ItemPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::ItemPageWgt) {
  ui->setupUi(this);

  this->initUi();
  this->initTable();
  this->bindUiToItem();
}

ItemPageWgt::~ItemPageWgt() { delete ui; }

void ItemPageWgt::onEnter(EPageModel) {
  ItemPtr ptr = DataSrv::instance().itemPtr();

  QSignalBlocker blocker(this);

  std::sort(ptr->m_peakPtrVect.begin(), ptr->m_peakPtrVect.end(),
      [](const PeakPtr &a, const PeakPtr &b) { return a && (!b || a->m_peakType < b->m_peakType); });

  // 基本参数 &测试参数
  this->loadItemToUi(ptr);

  const QSignalBlocker peakCountBlocker(ui->cbbPeakSize);
  const QSignalBlocker projectCountBlocker(ui->cbbSubItemSize);

  // 峰值信息
  const auto &peaks = ptr->m_peakPtrVect;
  ui->cbbPeakSize->setCurrentIndex(peaks.size() - 2);
  this->adjustPeakCount(peaks.size());
  // this->on_cbbPeakSize_currentIndexChanged(peaks.size() - 2);

  // 检测项目信息
  const auto &subs = ptr->m_subItemPtrVect;
  ui->cbbSubItemSize->setCurrentIndex(subs.size() - 1);
  this->adjustSubItemCount(subs.size());
  // this->on_cbbSubItemSize_currentIndexChanged(subs.size() - 1);

  for (int i = 0; i < m_subItemWgtVect.size() && i < subs.size(); ++i) {
    m_subItemWgtVect[i]->setSubItemPtr(subs.at(i));
  }

  refreshProjectTitles();

  // 检查数据库数据合法性
  if (ptr->m_subItemPtrVect.size() == 0 || ptr->m_sampTypePtrVect.size() == 0) {
    QMessageBox::critical(this, tr("错误"), tr("数据库错误！"));
    this->setEnabled(false);
    return;
  } else {
    for (auto sitPtr : ptr->m_subItemPtrVect) {
      if (sitPtr->m_rangePtrVect.size() == 0) {
        QMessageBox::critical(this, tr("错误"), tr("数据库错误！"));
        this->setEnabled(false);
        return;
      }
    }
  }
  this->setEnabled(true);
}

bool ItemPageWgt::onLeave(EPageModel next) {
  // Do not block navigation from unedited legacy items with no normal range.
  if (!isChangeData())
    return true;

  const auto validation = ensureValidOrPrompt();
  if (validation == ValidationResult::ContinueEdit)
    return false;
  if (validation == ValidationResult::DiscardChanges) {
    this->giveUp();
    return true;
  }

  // 3.没有修改数据可直接退出
  if (!isChangeData()) {
    return true;
  }

  // 4.提示用户做出选项
  QMessageBox msgBox(this);
  msgBox.setIcon(QMessageBox::Question);
  msgBox.setWindowTitle(tr("提示"));
  msgBox.setText(tr("是否保存更改？"));
  QPushButton *btnEdit =
      msgBox.addButton(tr("继续编辑"), QMessageBox::DestructiveRole);
  QPushButton *btnExit =
      msgBox.addButton(tr("放弃更改"), QMessageBox::RejectRole);
  QPushButton *btnSave =
      msgBox.addButton(tr("保存更改"), QMessageBox::AcceptRole);

  msgBox.setDefaultButton(btnSave);
  msgBox.exec();

  if (msgBox.clickedButton() == btnSave) {
    if (!this->doSave()) return false; // Persist or remain on the page.
  } else if (msgBox.clickedButton() == btnExit) {
    this->giveUp(); // 退出而不保存
  } else if (msgBox.clickedButton() == btnEdit) {
    return false; // 不退出
  }

  return true;
}

void ItemPageWgt::save() {
  const auto validation = ensureValidOrPrompt();
  if (validation == ValidationResult::ContinueEdit)
    return;
  if (validation == ValidationResult::DiscardChanges) {
    this->giveUp();
    this->onEnter(EItem);
    return;
  }
  this->doSave();
}

void ItemPageWgt::giveUp() {
  DataSrv::instance().resetItemPtr();

  m_delPeakVect.clear();
  m_delSubItemVect.clear();
  m_delSampTypeVect.clear();
  m_delBindingVect.clear();
  m_delBindingRangeVect.clear();
  for (auto subWgt : m_subItemWgtVect)
    subWgt->clearDelRangeVect();

  IPageWidget::giveUp();
}

bool ItemPageWgt::setPeakRange(int index, int start, int end) {
  const ItemPtr item = DataSrv::instance().itemPtr();
  if (!item || index < 0 || index >= item->m_peakPtrVect.size() ||
      !item->m_peakPtrVect[index] || start < 0 || start >= end ||
      end > static_cast<int>(item->m_collectingPoints))
    return false;
  const PeakPtr peak = item->m_peakPtrVect[index];
  if (peak->m_startPos == static_cast<quint32>(start) &&
      peak->m_endPos == static_cast<quint32>(end))
    return true;
  peak->m_startPos = static_cast<quint32>(start);
  peak->m_endPos = static_cast<quint32>(end);
  {
    // Keep dataChanged notifications so the table repaints immediately.
    // Suppress only the itemChanged feedback into the PeakPo.
    QScopedValueRollback<bool> syncing(m_syncingPeakModel, true);
    m_peakModel->setData(m_peakModel->index(index, 0), start, Qt::EditRole);
    m_peakModel->setData(m_peakModel->index(index, 1), end, Qt::EditRole);
  }
  setValueChange();
  emit peakRangesChanged();
  return true;
}

void ItemPageWgt::onPeakItemChanged(QStandardItem *item) {
  if (m_syncingPeakModel)
    return;
  ItemPtr ptr = DataSrv::instance().itemPtr();
  if (!item || !ptr)
    return;

  int row = item->row();
  if (row >= ptr->m_peakPtrVect.size())
    return;

  auto rp = ptr->m_peakPtrVect[row];
  switch (item->column()) {
  case 0:
    rp->m_startPos = item->data(Qt::DisplayRole).toInt();
    break;
  case 1:
    rp->m_endPos = item->data(Qt::DisplayRole).toInt();
    break;
  case 2:
    rp->m_number = item->data(Qt::DisplayRole).toInt();
    break;
  default:
    break;
  }
  this->setValueChange();
  emit peakRangesChanged();
}

void ItemPageWgt::onCollectingPointsChanged(int pointCount) {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  if (!ptr)
    return;

  const int previousPointCount = static_cast<int>(ptr->m_collectingPoints);
  if (hasPeakRangeOutsidePointCount(pointCount)) {
    QSignalBlocker blocker(ui->sbxColle);
    ui->sbxColle->setValue(previousPointCount);
    QMessageBox::warning(this, tr("警告"),
                         tr("峰值区间超出采样点数，无法修改采样点数！"));
    return;
  }

  m_peakDelegate->setMaximum(pointCount);
  if (previousPointCount == pointCount)
    return;

  ptr->m_collectingPoints = static_cast<quint32>(pointCount);
  this->setValueChange();
  emit peakRangesChanged();
}

void ItemPageWgt::onSampTypeItemChanged(QStandardItem *item) {
  ItemPtr ptr = DataSrv::instance().itemPtr();
  if (!item || !ptr)
    return;

  int row = item->row();
  if (row >= ptr->m_sampTypePtrVect.size())
    return;

  auto rp = ptr->m_sampTypePtrVect[row];

  rp->m_sampType = static_cast<SampType>(item->data(Qt::EditRole).toInt());

  this->setValueChange();
}

void ItemPageWgt::bindUiToItem() {
  auto ptrGetter = []() { return DataSrv::instance().itemPtr(); };

  auto bindText = [this, ptrGetter](QLineEdit *le, QString ItemPo::*member) {
    connect(
        le, &QLineEdit::textChanged, this,
        [ptrGetter, member, this](const QString &v) {
          if (auto p = ptrGetter())
            p.data()->*member = v;
          this->setValueChange();
        },
        Qt::UniqueConnection);
  };

  auto bindUInt = [this, ptrGetter](QSpinBox *sb, quint32 ItemPo::*member) {
    connect(
        sb, qOverload<int>(&QSpinBox::valueChanged), this,
        [ptrGetter, member, this](int v) {
          if (auto p = ptrGetter())
            p.data()->*member = static_cast<quint32>(v);

          this->setValueChange();
        },
        Qt::UniqueConnection);
  };

  auto bindBool = [this, ptrGetter](QCheckBox *ck, bool ItemPo::*member) {
    connect(
        ck, &QCheckBox::toggled, this,
        [ptrGetter, member, this](bool b) {
          if (auto p = ptrGetter())
            p.data()->*member = b;

          this->setValueChange();
        },
        Qt::UniqueConnection);
  };

  auto bindDate = [this, ptrGetter](QDateEdit *de, QDate ItemPo::*member) {
    connect(
        de, &QDateEdit::dateChanged, this,
        [ptrGetter, member, this](const QDate &d) {
          if (auto p = ptrGetter())
            p.data()->*member = d;

          this->setValueChange();
        },
        Qt::UniqueConnection);
  };

  connect(
      ui->cbbDevType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [ptrGetter, this](int idx) {
        if (auto p = ptrGetter())
          p->m_deviceType = static_cast<DeviceType>(idx);

        this->setValueChange();
      },
      Qt::UniqueConnection);
  bindText(ui->letCode, &ItemPo::m_code);
  bindText(ui->letName, &ItemPo::m_name);
  bindText(ui->letBatch, &ItemPo::m_batchNumber);
  bindUInt(ui->sbxSerial, &ItemPo::m_serialNumber);
  bindDate(ui->detExpire, &ItemPo::m_expiration);
  connect(ui->sbxColle, qOverload<int>(&QSpinBox::valueChanged), this,
          &ItemPageWgt::onCollectingPointsChanged, Qt::UniqueConnection);

  connect(
      ui->cbbPeakType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [ptrGetter, this](int idx) {
        if (auto p = ptrGetter())
          p->m_peakAlgor = static_cast<PeakAlgor>(idx);

        this->setValueChange();
      },
      Qt::UniqueConnection);
  bindUInt(ui->sbxHatch, &ItemPo::m_incubationTime);
  bindBool(ui->cbxIsRmBottom, &ItemPo::m_isRemoveBase);

  bindBool(ui->cbxIsTop, &ItemPo::m_isToTop);
  bindUInt(ui->sbxTopThreshold, &ItemPo::m_topThreshold);
  bindBool(ui->cbxIsBootom, &ItemPo::m_isToBottom);
  bindUInt(ui->sbxBottomThreshold, &ItemPo::m_bottomThreshold);
  connect(
      ui->cbbTopType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [ptrGetter, this](int idx) {
        if (auto p = ptrGetter())
          p->m_topPeakType = static_cast<PeakType>(idx);

        this->setValueChange();
      },
      Qt::UniqueConnection);
  connect(
      ui->cbbBottomType, qOverload<int>(&QComboBox::currentIndexChanged), this,
      [ptrGetter, this](int idx) {
        if (auto p = ptrGetter())
          p->m_bottomPeakType = static_cast<PeakType>(idx);

        this->setValueChange();
      },
      Qt::UniqueConnection);

  connect(m_peakModel, &QStandardItemModel::itemChanged, this,
          &ItemPageWgt::onPeakItemChanged, Qt::UniqueConnection);
  connect(m_sampTypeModel, &QStandardItemModel::itemChanged, this,
          &ItemPageWgt::onSampTypeItemChanged, Qt::UniqueConnection);
}

void ItemPageWgt::loadItemToUi(const ItemPtr &p) {
  QSignalBlocker blocker(this);
  QSignalBlocker topBlocker(ui->cbbTopType);
  QSignalBlocker bottomBlocker(ui->cbbBottomType);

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

  ui->cbbTopType->setEnabled(p->m_isToTop);
  ui->sbxTopThreshold->setEnabled(p->m_isToTop);

  ui->cbbBottomType->setEnabled(p->m_isToBottom);
  ui->sbxBottomThreshold->setEnabled(p->m_isToBottom);

  loadPeakModel(p);
  loadSpTyModel(p);

  m_peakDelegate->setMaximum(ui->sbxColle->value());
}

void ItemPageWgt::loadPeakModel(const ItemPtr &ptr) {
  m_peakModel->blockSignals(true);
  const auto &vect = ptr->m_peakPtrVect;
  for (int r = 0; r < m_peakMax; ++r) {
    ui->tableView->setRowHidden(r, (r >= vect.size()));
    if (r < vect.size()) {
      const auto &rp = vect.at(r);
      m_peakModel->setData(m_peakModel->index(r, 0), rp->m_startPos);
      m_peakModel->setData(m_peakModel->index(r, 1), rp->m_endPos);
      m_peakModel->setData(m_peakModel->index(r, 2), rp->m_number);
    }
  }
  m_peakModel->blockSignals(false);
}

void ItemPageWgt::loadSpTyModel(const ItemPtr &ptr) {
  m_sampTypeModel->blockSignals(true);

  const auto &vect = ptr->m_sampTypePtrVect;
  for (int r = 0; r < m_sampTypeMax; ++r) {
    ui->listViewSamp->setRowHidden(r, (r >= vect.size()));
    if (r < vect.size()) {
      const auto &stPtr = vect.at(r);
      m_sampTypeModel->setData(m_sampTypeModel->index(r, 0),
                               (int)stPtr->m_sampType);
      // m_sampTypeModel->setData(m_sampTypeModel->index(r, 0),
      //                          (int)sp->m_sampType, Qt::UserRole);
    }
  }

  m_sampTypeModel->blockSignals(false);
}

void ItemPageWgt::on_cbbSubItemSize_currentIndexChanged(int idx) {
  adjustSubItemCount(idx + 1);
  emit valueChange();
}

void ItemPageWgt::initUi() {
  // 圆角检测项目
  // ui->listViewSamp->setItemDelegate(new RoundedItemDelegate());
  ui->listViewSamp->viewport()->setMouseTracking(true);

  // 限制输入
  QRegularExpression re(QStringLiteral("^[A-Za-z0-9_-]+$"),
                        QRegularExpression::UseUnicodePropertiesOption);
  QRegularExpression re_with_cn(QStringLiteral("^[\\p{L}\\p{N}_-]+$"),
                                QRegularExpression::UseUnicodePropertiesOption);
  ui->letBatch->setValidator(new QRegularExpressionValidator(re, this));
  ui->letCode->setValidator(new QRegularExpressionValidator(re, this));
  ui->letName->setValidator(new QRegularExpressionValidator(re_with_cn, this));

  for (int i = 4; i < static_cast<int>(kMaxPeaks); ++i) {
    const QString name = EnumMappings::toText(static_cast<PeakType>(i));
    ui->cbbTopType->addItem(name);
    ui->cbbBottomType->addItem(name);
  }

  for (int i = 0; i < kMaxSubItems; ++i) {
    auto *widget = new SubItemWgt(this);
    widget->hide(); // 未加入项目页签的预创建控件保持隐藏。
    m_subItemWgtVect.append(widget);
    connect(widget, &SubItemWgt::valueChange, this, &ItemPageWgt::setValueChange);
  }

  for (auto *widget : m_subItemWgtVect)
    connect(widget, &SubItemWgt::valueChange, this, &ItemPageWgt::refreshProjectTitles);
}

void ItemPageWgt::initTable() {
  m_peakModel = new QStandardItemModel(m_peakMax, 3, this);
  for (int i = 0; i < m_peakMax; ++i) {
    m_peakModel->setHeaderData(i, Qt::Vertical,
                               EnumMappings::toText(static_cast<PeakType>(i)));
    m_peakModel->setHeaderData(i, Qt::Vertical, i, Qt::UserRole);
  }

  m_peakModel->setHeaderData(0, Qt::Horizontal, tr("起点"));
  m_peakModel->setHeaderData(1, Qt::Horizontal, tr("终点"));
  m_peakModel->setHeaderData(2, Qt::Horizontal, tr("取值"));

  ui->tableView->setModel(m_peakModel);
  m_peakDelegate = new SpinBoxDelegate(ui->tableView);
  m_peakDelegate->setMaximum(ui->sbxColle->value());
  ui->tableView->setItemDelegate(m_peakDelegate);
  ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

  m_sampTypeModel = new QStandardItemModel(m_sampTypeMax, 1, this);

  QMap<QVariant, QString> sampleItems;
  for (const auto &[value, text] : EnumMappings::allSampType())
    sampleItems.insert(value, text);

  auto *listDeleg =
      new ComboBoxDelegate(sampleItems, ui->listViewSamp, /*minRowHeight=*/25);
  ui->listViewSamp->setItemDelegateForColumn(0, listDeleg);
  ui->listViewSamp->setModel(m_sampTypeModel);
}

void ItemPageWgt::adjustSubItemCount(int newCount) {
  newCount = qBound(1, newCount, kMaxSubItems);
  ItemPtr itemPtr = DataSrv::instance().itemPtr();
  if (!itemPtr)
    return;

  int oldCount = itemPtr->m_subItemPtrVect.size();

  if (newCount > oldCount) { // 追加
    for (int i = oldCount; i < newCount; ++i) {
      SubItemPtr subPtr;
      if (!m_delSubItemVect.isEmpty()) {
        subPtr = m_delSubItemVect.takeLast();
      } else {
        subPtr = QSharedPointer<SubItemPo>::create();
        subPtr->m_id = -1;
        subPtr->m_name = QString("Item%1").arg(i + 1);
        // subPtr->m_itemType = static_cast<ItemType>(i);
        subPtr->m_itemPtr = itemPtr;

        for (int j = 0; j < 6; j++) {
          RangePtr range(new RangePo);

          range->m_id = -1;
          range->m_minValue = j * 10;
          range->m_maxValue = range->m_minValue + 10;
          range->m_label = "";
          range->m_isNormal = (j == 0);
          range->m_subItemPtr = subPtr;
          subPtr->m_rangePtrVect << range;
        }
      }
      itemPtr->m_subItemPtrVect.append(subPtr);

      m_subItemWgtVect[i]->setSubItemPtr(subPtr);
    }
  } else if (newCount < oldCount) { // 删除多余
    for (int i = oldCount - 1; i >= newCount; --i) {
      SubItemPtr subPtr = itemPtr->m_subItemPtrVect.takeLast();
      m_delSubItemVect.append(subPtr);
    }
    pruneBindings();
  }

  ui->tabWidget->clear();
  for (int i = 0; i < newCount && i < m_subItemWgtVect.size(); ++i) {
    ui->tabWidget->addTab(m_subItemWgtVect[i], QString());
  }
  refreshProjectTitles();
}

bool ItemPageWgt::doSave() {
  PeakPtrVect delPeakVect;
  RangePtrVect delRangeVect;
  SubItemPtrVect delSubItemVect;
  SampTypePtrVect delSampTypeVect;

  for (auto subWgt : m_subItemWgtVect) {
    for (auto range : subWgt->delRangeVect()) {
      if (range->m_id > 0)
        delRangeVect.append(range);
    }
  }

  for (auto peak : m_delPeakVect) {
    if (peak->m_id != -1)
      delPeakVect.append(peak);
  }

  for (auto subItem : m_delSubItemVect) {
    if (subItem->m_id != -1)
      delSubItemVect.append(subItem);
  }

  for (auto sampType : m_delSampTypeVect) {
    if (sampType->m_id != -1)
      delSampTypeVect.append(sampType);
  }

  ItemPtr ptr = DataSrv::instance().itemPtr();
  pruneBindings();
  qx::QxSession session;
  if (!m_delBindingRangeVect.isEmpty()) {
    RangePtrVect deleted;
    for (const auto &range : m_delBindingRangeVect)
      if (range && range->m_id > 0) deleted.append(range);
    if (!deleted.isEmpty()) session += qx::dao::destroy_by_id(deleted);
  }
  if (!m_delBindingVect.isEmpty()) {
    CalibrationBindingPtrVect deleted;
    for (const auto &binding : m_delBindingVect)
      if (binding && binding->m_id > 0) deleted.append(binding);
    if (!deleted.isEmpty()) session += qx::dao::destroy_by_id(deleted);
  }
  if (!delPeakVect.isEmpty())
    session += qx::dao::destroy_by_id(delPeakVect);
  if (!delRangeVect.isEmpty())
    session += qx::dao::destroy_by_id(delRangeVect);
  if (!delSubItemVect.isEmpty())
    session += qx::dao::destroy_by_id(delSubItemVect);
  if (!delSampTypeVect.isEmpty())
    session += qx::dao::destroy_by_id(delSampTypeVect);

  if (session.isValid())
    session += qx::dao::save_with_relation_recursive(
        ptr, qx::dao::save_mode::e_check_insert_or_update, session.database());
  if (!session.isValid() || !session.commit()) {
    const QString reason = session.lastError().text();
    session.rollback();
    LOG_WARN << "Item save failed:" << reason;
    QMessageBox::warning(this, tr("保存失败"),
                         tr("项目及拟合绑定保存失败：%1").arg(reason));
    return false;
  }

  for (auto subWgt : m_subItemWgtVect)
    subWgt->clearDelRangeVect();

  m_delPeakVect.clear();
  m_delSubItemVect.clear();
  m_delSampTypeVect.clear();
  m_delBindingVect.clear();
  m_delBindingRangeVect.clear();

  IPageWidget::save();
  return true;
}

ItemPageWgt::ValidationResult ItemPageWgt::ensureValidOrPrompt() {
  const QString message = firstInvalidMessage();
  if (message.isEmpty())
    return ValidationResult::Valid;

  QMessageBox msgBox(this);
  msgBox.setIcon(QMessageBox::Warning);
  msgBox.setWindowTitle(tr("提示"));
  msgBox.setText(message);
  QPushButton *btnEdit =
      msgBox.addButton(tr("继续编辑"), QMessageBox::DestructiveRole);
  QPushButton *btnExit =
      msgBox.addButton(tr("放弃更改"), QMessageBox::RejectRole);

  msgBox.setDefaultButton(btnEdit);
  msgBox.exec();

  if (msgBox.clickedButton() == btnExit)
    return ValidationResult::DiscardChanges;
  return ValidationResult::ContinueEdit;
}

QString ItemPageWgt::firstInvalidMessage() const {
  if (ui->letBatch->text().trimmed().isEmpty() ||
      ui->letName->text().trimmed().isEmpty() ||
      ui->letCode->text().trimmed().isEmpty()) {
    return tr("试剂批号、项目名称和项目代号不能为空！");
  }

  // 1.样本类型不能重复
  if (hasDuplicateSampType())
    return tr("不能出现重复样本类型！");

  // 2.峰值区间必须起点大于终点
  if (hasInvalidPeakRange())
    return tr("峰值区间终点必须大于起点！");

  if (hasPeakRangeOutsidePointCount(ui->sbxColle->value()))
    return tr("峰值区间不能超出采样点数！");

  // 3.项目名称必须不能相同
  if (hasSampItemName())
    return tr("注意项目名称、项目代号和试剂批号！！");

  // 4.检测项目区间终点必须大于起点！
  if (hasInvalidItemRange())
    return tr("检测项目区间终点必须大于起点！");

  for (int i = 0; i < ui->tabWidget->count(); ++i) {
    if (m_subItemWgtVect[i]->normalRangeIsInvalid())
      return tr("每个检测项目必须且只能选择一个正常范围！");
  }

  return QString();
}

bool ItemPageWgt::hasDuplicateSampType() const {
  QSet<int> seen;
  for (int row = 0; row < m_sampTypeModel->rowCount(); ++row) {
    if (ui->listViewSamp->isRowHidden(row))
      continue;
    int v = m_sampTypeModel->data(m_sampTypeModel->index(row, 0), Qt::EditRole)
                .toInt();
    if (seen.contains(v))
      return true;
    seen.insert(v);
  }
  return false;
}

bool ItemPageWgt::hasInvalidPeakRange() const {
  for (int i = 0; i < m_peakModel->rowCount(); ++i) {
    if (ui->tableView->isRowHidden(i))
      break; // 你隐藏的是尾部，break OK
    if (m_peakModel->data(m_peakModel->index(i, 0)).toInt() >=
        m_peakModel->data(m_peakModel->index(i, 1)).toInt())
      return true;
  }
  return false;
}

bool ItemPageWgt::hasPeakRangeOutsidePointCount(int pointCount) const {
  const ItemPtr ptr = DataSrv::instance().itemPtr();
  if (!ptr)
    return false;

  for (const PeakPtr &peak : ptr->m_peakPtrVect) {
    if (!peak)
      continue;
    if (static_cast<int>(peak->m_startPos) > pointCount ||
        static_cast<int>(peak->m_endPos) > pointCount) {
      return true;
    }
  }
  return false;
}

bool ItemPageWgt::hasSampItemName() const {
  ItemPtr ptr = DataSrv::instance().itemPtr();

  qx_query query;
  query.where("t_item.batch_number")
      .isEqualTo(ui->letBatch->text())
      .and_OpenParenthesis("t_item.code")
      .isEqualTo(ui->letCode->text())
      .or_("t_item.name")
      .isEqualTo(ui->letName->text())
      .closeParenthesis()
      .and_("t_item.id")
      .isNotEqualTo(static_cast<qlonglong>(ptr->m_id));

  LOG_INFO << ui->letBatch->text() << ui->letCode->text() << ui->letName->text()
           << qx::dao::count<ItemPo>(query);

  if (qx::dao::count<ItemPo>(query) >= 1) {
    return true;
  }
  return false;
}

bool ItemPageWgt::hasInvalidItemRange() const {
  const int activeSubCount = ui->tabWidget->count();
  for (int i = 0; i < activeSubCount && i < m_subItemWgtVect.size(); ++i) {
    if (!m_subItemWgtVect[i]->rangeIsInvalid())
      return true;
  }

  return false;
}

void ItemPageWgt::adjustPeakCount(int newCount) {
  newCount = qBound(2, newCount, m_peakMax);
  ItemPtr itemPtr = DataSrv::instance().itemPtr();
  if (!itemPtr)
    return;

  int oldCount = itemPtr->m_peakPtrVect.size();

  if (newCount > oldCount) { // 追加
    for (int i = oldCount; i < newCount; ++i) {
      PeakPtr peakPtr;
      if (!m_delPeakVect.isEmpty()) {
        peakPtr = m_delPeakVect.takeLast();
      } else {
        peakPtr = QSharedPointer<PeakPo>::create();
        peakPtr->m_id = -1;
        peakPtr->m_startPos = 0;
        peakPtr->m_endPos = 100;
        peakPtr->m_number = 20;
        peakPtr->m_peakType = static_cast<PeakType>(i);
        peakPtr->m_itemPtr = itemPtr;
      }
      // 显示行，并把内存数据写到界面
      ui->tableView->setRowHidden(itemPtr->m_peakPtrVect.size(), false);
      m_peakModel->setData(m_peakModel->index(i, 0), peakPtr->m_startPos);
      m_peakModel->setData(m_peakModel->index(i, 1), peakPtr->m_endPos);
      m_peakModel->setData(m_peakModel->index(i, 2), peakPtr->m_number);
      itemPtr->m_peakPtrVect.append(peakPtr);
    }
  } else if (newCount < oldCount) { // 删除多余
    for (int i = oldCount - 1; i >= newCount; --i) {
      PeakPtr subPtr = itemPtr->m_peakPtrVect.takeLast();
      m_delPeakVect.append(subPtr);
      ui->tableView->setRowHidden(itemPtr->m_peakPtrVect.size(), true);
    }
  }
}

void ItemPageWgt::on_cbbPeakSize_currentIndexChanged(int index) {
  adjustPeakCount(index + 2);
  emit valueChange();
  emit peakRangesChanged();
}

void ItemPageWgt::on_cbxIsTop_clicked(bool checked) {
  ui->cbbTopType->setEnabled(checked);
  ui->sbxTopThreshold->setEnabled(checked);
}

void ItemPageWgt::on_cbxIsBootom_clicked(bool checked) {
  ui->cbbBottomType->setEnabled(checked);
  ui->sbxBottomThreshold->setEnabled(checked);
}

void ItemPageWgt::on_btnAddSt_clicked() {
  ItemPtr itemPtr = DataSrv::instance().itemPtr();
  if (!itemPtr)
    return;

  if (itemPtr->m_sampTypePtrVect.size() >= 6)
    return;

  SampTypePtr stPtr;
  if (!m_delSampTypeVect.isEmpty()) {
    stPtr = m_delSampTypeVect.takeLast();
  } else {
    stPtr = QSharedPointer<SampTypePo>::create();
    stPtr->m_id = -1;
    stPtr->m_sampType = SampType::WholeBlood;
    stPtr->m_itemPtr = itemPtr;
  }

  ui->listViewSamp->setRowHidden(itemPtr->m_sampTypePtrVect.size(), false);
  m_sampTypeModel->setData(
      m_sampTypeModel->index(itemPtr->m_sampTypePtrVect.size(), 0),
      (int)stPtr->m_sampType);
  // m_sampTypeModel->setData(
  //     m_sampTypeModel->index(itemPtr->m_sampTypePtrVect.size(), 0),
  //     (int)stPtr->m_sampType, Qt::UserRole);
  itemPtr->m_sampTypePtrVect << stPtr;
  this->setValueChange();
}

void ItemPageWgt::on_btnDelSt_clicked() {
  ItemPtr itemPtr = DataSrv::instance().itemPtr();
  if (!itemPtr)
    return;

  if (itemPtr->m_sampTypePtrVect.size() <= 1)
    return;

  auto stPtr = itemPtr->m_sampTypePtrVect.takeLast();
  m_delSampTypeVect.append(stPtr);

  pruneBindings();

  ui->listViewSamp->setRowHidden(itemPtr->m_sampTypePtrVect.size(), true);
  this->setValueChange();
}

void ItemPageWgt::pruneBindings() {
  const auto item = DataSrv::instance().itemPtr();
  if (!item) return;
  for (int i = item->m_bindingPtrVect.size() - 1; i >= 0; --i) {
    const auto &binding = item->m_bindingPtrVect.at(i);
    if (binding &&
        item->m_subItemPtrVect.contains(binding->m_subItemPtr) &&
        item->m_sampTypePtrVect.contains(binding->m_sampTypePtr))
      continue;
    if (binding) m_delBindingVect.append(binding);
    item->m_bindingPtrVect.removeAt(i);
  }
}

void ItemPageWgt::on_btnBindings_clicked() {
  const auto item = DataSrv::instance().itemPtr();
  if (calibration_ui::editBindings(item, m_delBindingVect,
                                   m_delBindingRangeVect, this))
    emit valueChange();
}

void ItemPageWgt::refreshProjectTitles() {
  const auto item = DataSrv::instance().itemPtr();
  if (!item) return;
  for (int i = 0; i < ui->tabWidget->count() && i < item->m_subItemPtrVect.size(); ++i) {
    const QString name = item->m_subItemPtrVect[i]->m_name.trimmed();
    ui->tabWidget->setTabText(i, name.isEmpty() ? tr("项目%1").arg(i + 1) : name);
  }
}
