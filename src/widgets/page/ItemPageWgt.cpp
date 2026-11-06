#include "ItemPageWgt.h"
#include "database/item/ItemValidation.h"
#include "database/show/EnumMappings.h"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "ui_ItemPageWgt.h"
#include "widgets/widget/SubItemWgt.h"
#include "widgets/widget/delegate/ComboBoxDelegate.h"
#include "widgets/widget/delegate/SpinBoxDelegate.h"
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QRegularExpressionValidator>
#include <QScopedValueRollback>
#include <algorithm>

ItemPageWgt::ItemPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::ItemPageWgt) {
  ui->setupUi(this);
  initUi();
  initTable();
  bindUiToItem();
  connect(&ItemEditSession::instance(), &ItemEditSession::itemChanged, this,
          [this] {
            if (!m_publishing)
              reload();
          });
  reload();
}
ItemPageWgt::~ItemPageWgt() { delete ui; }
void ItemPageWgt::onEnter(EPageModel) { reload(); }
bool ItemPageWgt::onLeave(EPageModel) {
  if (!ItemEditSession::instance().hasItem())
    return true;
  QString error;
  if (flushEditors(&error))
    return true;
  QMessageBox::warning(this, tr("项目参数无效"), error);
  return false;
}
void ItemPageWgt::save() {
  QString error;
  if (!flushEditors(&error)) {
    QMessageBox::warning(this, tr("保存失败"), error);
    return;
  }
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return;
  const auto &document = session.current();
  const bool duplicate = ItemRepository::instance().exists(
      document.code, document.name, document.batchNumber, document.id, &error);
  if (duplicate && error.isEmpty())
    error = tr("项目名称或代号与同批号项目重复。");
  if (!error.isEmpty() || !session.commit(&error)) {
    QMessageBox::warning(this, tr("保存失败"), error);
    return;
  }
  IPageWidget::save();
}
void ItemPageWgt::giveUp() {
  m_pendingText = false;
  ItemEditSession::instance().discard();
  reload();
  IPageWidget::giveUp();
}
bool ItemPageWgt::publish(ItemPo next, bool reloadUi) {
  if (m_loading)
    return false;
  QString error;
  bool accepted;
  {
    QScopedValueRollback<bool> publishing(m_publishing, true);
    accepted =
        ItemEditSession::instance().replaceWorking(std::move(next), &error);
  }
  if (!accepted) {
    emit readyMessage(error);
    setToolTip(error);
  } else {
    setToolTip({});
    refreshProjectTitles();
  }
  if (reloadUi)
    reload();
  return accepted;
}
bool ItemPageWgt::flushEditors(QString *error) {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return true;
  auto candidate = session.current();
  candidate.code = ui->letCode->text().trimmed();
  candidate.name = ui->letName->text().trimmed();
  candidate.batchNumber = ui->letBatch->text().trimmed();
  if (candidate.code.isEmpty() || candidate.name.isEmpty() ||
      candidate.batchNumber.isEmpty()) {
    // An untouched default document can be inspected before entering its name.
    if (!m_pendingText)
      return true;
    if (error)
      *error = tr("试剂批号、项目名称和项目代号不能为空。");
    return false;
  }
  const auto validation = validateItem(candidate);
  if (!validation) {
    if (error)
      *error = validation.message();
    return false;
  }
  if (!publish(std::move(candidate))) {
    if (error)
      *error = toolTip();
    return false;
  }
  m_pendingText = false;
  return true;
}
bool ItemPageWgt::setPeakRange(int index, int start, int end) {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem() || index < 0 ||
      index >= session.current().peaks.size())
    return false;
  auto candidate = session.current();
  candidate.peaks[index].startPos = start;
  candidate.peaks[index].endPos = end;
  if (!publish(std::move(candidate)))
    return false;
  {
    QScopedValueRollback<bool> loading(m_loading, true);
    m_peakModel->setData(m_peakModel->index(index, 0), start);
    m_peakModel->setData(m_peakModel->index(index, 1), end);
  }
  emit peakRangesChanged();
  return true;
}
void ItemPageWgt::onPeakItemChanged(QStandardItem *item) {
  auto &session = ItemEditSession::instance();
  if (m_loading || !item || !session.hasItem() ||
      item->row() >= session.current().peaks.size())
    return;
  auto candidate = session.current();
  auto &peak = candidate.peaks[item->row()];
  const int value = item->data(Qt::EditRole).toInt();
  if (item->column() == 0)
    peak.startPos = value;
  else if (item->column() == 1)
    peak.endPos = value;
  else if (item->column() == 2)
    peak.number = value;
  if (!publish(std::move(candidate))) {
    QScopedValueRollback<bool> loading(m_loading, true);
    const auto &current = session.current().peaks[item->row()];
    const int oldValue = item->column() == 0   ? current.startPos
                         : item->column() == 1 ? current.endPos
                                               : current.number;
    item->setData(oldValue, Qt::EditRole);
    return;
  }
  emit peakRangesChanged();
}
void ItemPageWgt::onCollectingPointsChanged(int count) {
  auto &session = ItemEditSession::instance();
  if (m_loading || !session.hasItem())
    return;
  auto candidate = session.current();
  candidate.collectingPoints = count;
  if (!publish(std::move(candidate))) {
    QSignalBlocker blocker(ui->sbxColle);
    ui->sbxColle->setValue(session.current().collectingPoints);
    return;
  }
  m_peakDelegate->setMaximum(count);
  emit peakRangesChanged();
}
void ItemPageWgt::onSampTypeItemChanged(QStandardItem *item) {
  auto &session = ItemEditSession::instance();
  if (m_loading || !item || !session.hasItem() ||
      item->row() >= session.current().sampleTypes.size())
    return;
  auto candidate = session.current();
  candidate.sampleTypes[item->row()].sampleType =
      item->data(Qt::EditRole).toInt();
  if (!publish(std::move(candidate))) {
    QScopedValueRollback<bool> loading(m_loading, true);
    item->setData(int(session.current().sampleTypes[item->row()].sampleType),
                  Qt::EditRole);
  }
}
void ItemPageWgt::bindUiToItem() {
  auto bindText = [this](QLineEdit *editor) {
    connect(editor, &QLineEdit::textEdited, this, [this] {
      if (!m_loading)
        m_pendingText = true;
    });
    connect(editor, &QLineEdit::editingFinished, this, [this] {
      if (m_loading || !m_pendingText)
        return;
      QString error;
      if (!flushEditors(&error)) {
        emit readyMessage(error);
      }
    });
  };
  bindText(ui->letCode);
  bindText(ui->letName);
  bindText(ui->letBatch);
  auto change = [this](auto mutate) {
    auto &session = ItemEditSession::instance();
    if (m_loading || !session.hasItem())
      return;
    auto next = session.current();
    mutate(next);
    publish(std::move(next));
  };
  auto bindNumber = [this, change](QSpinBox *editor, qint64 ItemPo::*field) {
    connect(editor, qOverload<int>(&QSpinBox::valueChanged), this,
            [change, field](int value) {
              change([=](auto &doc) { doc.*field = value; });
            });
  };
  auto bindBool = [this, change](QCheckBox *editor, bool ItemPo::*field) {
    connect(editor, &QCheckBox::toggled, this, [change, field](bool value) {
      change([=](auto &doc) { doc.*field = value; });
    });
  };
  auto bindEnum = [this, change](QComboBox *editor, auto field) {
    connect(editor, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [change, field](int value) {
              change([=](auto &doc) {
                doc.*field =
                    static_cast<std::decay_t<decltype(doc.*field)>>(value);
              });
            });
  };
  bindNumber(ui->sbxSerial, &ItemPo::serialNumber);
  bindNumber(ui->sbxHatch, &ItemPo::incubationTime);
  bindNumber(ui->sbxTopThreshold, &ItemPo::topThreshold);
  bindNumber(ui->sbxBottomThreshold, &ItemPo::bottomThreshold);
  bindBool(ui->cbxIsRmBottom, &ItemPo::isRemoveBase);
  bindBool(ui->cbxIsTop, &ItemPo::isToTop);
  bindBool(ui->cbxIsBootom, &ItemPo::isToBottom);
  bindEnum(ui->cbbDevType, &ItemPo::deviceType);
  bindEnum(ui->cbbPeakType, &ItemPo::peakAlgor);
  bindEnum(ui->cbbTopType, &ItemPo::topPeakType);
  bindEnum(ui->cbbBottomType, &ItemPo::bottomPeakType);
  connect(ui->detExpire, &QDateEdit::dateChanged, this,
          [change](const QDate &date) {
            change([=](auto &doc) { doc.expiration = date; });
          });
  connect(ui->sbxColle, qOverload<int>(&QSpinBox::valueChanged), this,
          &ItemPageWgt::onCollectingPointsChanged);
  connect(m_peakModel, &QStandardItemModel::itemChanged, this,
          &ItemPageWgt::onPeakItemChanged);
  connect(m_sampTypeModel, &QStandardItemModel::itemChanged, this,
          &ItemPageWgt::onSampTypeItemChanged);
}
void ItemPageWgt::reload() {
  QScopedValueRollback<bool> loading(m_loading, true);
  auto &session = ItemEditSession::instance();
  setEnabled(session.hasItem());
  if (!session.hasItem())
    return;
  const auto &p = session.current();
  m_pendingText = false;
  ui->cbbDevType->setCurrentIndex(int(p.deviceType));
  ui->letCode->setText(p.code);
  ui->letName->setText(p.name);
  ui->letBatch->setText(p.batchNumber);
  ui->sbxSerial->setValue(int(p.serialNumber));
  ui->detExpire->setDate(p.expiration);
  ui->sbxColle->setValue(p.collectingPoints);
  ui->cbbPeakType->setCurrentIndex(int(p.peakAlgor));
  ui->sbxHatch->setValue(int(p.incubationTime));
  ui->cbxIsRmBottom->setChecked(p.isRemoveBase);
  ui->cbxIsTop->setChecked(p.isToTop);
  ui->sbxTopThreshold->setValue(int(p.topThreshold));
  ui->cbbTopType->setCurrentIndex(int(p.topPeakType));
  ui->cbxIsBootom->setChecked(p.isToBottom);
  ui->sbxBottomThreshold->setValue(int(p.bottomThreshold));
  ui->cbbBottomType->setCurrentIndex(int(p.bottomPeakType));
  on_cbxIsTop_clicked(p.isToTop);
  on_cbxIsBootom_clicked(p.isToBottom);
  m_peakDelegate->setMaximum(p.collectingPoints);
  ui->cbbPeakSize->setCurrentIndex(p.peaks.size() - 2);
  for (int row = 0; row < m_peakMax; ++row) {
    ui->tableView->setRowHidden(row, row >= p.peaks.size());
    if (row < p.peaks.size()) {
      const auto &peak = p.peaks[row];
      m_peakModel->setData(m_peakModel->index(row, 0), peak.startPos);
      m_peakModel->setData(m_peakModel->index(row, 1), peak.endPos);
      m_peakModel->setData(m_peakModel->index(row, 2), peak.number);
    }
  }
  const int selectedSample = ui->listViewSamp->currentIndex().row();
  for (int row = 0; row < m_sampTypeMax; ++row) {
    ui->listViewSamp->setRowHidden(row, row >= p.sampleTypes.size());
    if (row < p.sampleTypes.size())
      m_sampTypeModel->setData(m_sampTypeModel->index(row, 0),
                               int(p.sampleTypes[row].sampleType));
  }
  if (!p.sampleTypes.isEmpty())
    ui->listViewSamp->setCurrentIndex(m_sampTypeModel->index(
        qBound(0, selectedSample, p.sampleTypes.size() - 1), 0));
  ui->cbbSubItemSize->setCurrentIndex(p.subItems.size() - 1);
  const int selectedTab = ui->tabWidget->currentIndex();
  ui->tabWidget->clear();
  for (int row = 0; row < p.subItems.size() && row < m_subItemWgtVect.size();
       ++row) {
    m_subItemWgtVect[row]->setDetectionItem(p.subItems[row]);
    ui->tabWidget->addTab(m_subItemWgtVect[row], p.subItems[row].name);
  }
  if (ui->tabWidget->count())
    ui->tabWidget->setCurrentIndex(
        qBound(0, selectedTab, ui->tabWidget->count() - 1));
  refreshProjectTitles();
  updateSampleRowActions();
}
void ItemPageWgt::initUi() {
  const QRegularExpression ascii("^[A-Za-z0-9_-]+$");
  const QRegularExpression unicode(QStringLiteral("^[\\p{L}\\p{N}_-]+$"));
  ui->letBatch->setValidator(new QRegularExpressionValidator(ascii, this));
  ui->letCode->setValidator(new QRegularExpressionValidator(ascii, this));
  ui->letName->setValidator(new QRegularExpressionValidator(unicode, this));
  for (int i = 4; i < m_peakMax; ++i) {
    const auto name = EnumMappings::toText(PeakType(i));
    ui->cbbTopType->addItem(name);
    ui->cbbBottomType->addItem(name);
  }
  for (int row = 0; row < kMaxSubItems; ++row) {
    auto *widget = new SubItemWgt(this);
    widget->hide();
    m_subItemWgtVect.append(widget);
    connect(widget, &SubItemWgt::valueChange, this, [this, widget] {
      auto &session = ItemEditSession::instance();
      if (m_loading || !session.hasItem())
        return;
      auto candidate = session.current();
      const auto sub = widget->detectionItem();
      auto *target = findEntityById(candidate.subItems, sub.id);
      if (!target)
        return;
      *target = sub;
      if (!publish(std::move(candidate))) {
        if (const auto *current =
                findEntityById(session.current().subItems, sub.id))
          widget->setDetectionItem(*current);
      }
    });
  }
}
void ItemPageWgt::initTable() {
  m_peakModel = new QStandardItemModel(m_peakMax, 3, this);
  for (int i = 0; i < m_peakMax; ++i)
    m_peakModel->setHeaderData(i, Qt::Vertical,
                               EnumMappings::toText(PeakType(i)));
  m_peakModel->setHorizontalHeaderLabels({tr("起点"), tr("终点"), tr("取值")});
  ui->tableView->setModel(m_peakModel);
  m_peakDelegate = new SpinBoxDelegate(ui->tableView);
  ui->tableView->setItemDelegate(m_peakDelegate);
  ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  m_sampTypeModel = new QStandardItemModel(m_sampTypeMax, 1, this);
  QMap<QVariant, QString> sampleItems;
  for (const auto &entry : EnumMappings::allSampType())
    sampleItems.insert(entry.first, entry.second);
  ui->listViewSamp->setItemDelegateForColumn(
      0, new ComboBoxDelegate(sampleItems, ui->listViewSamp, 25));
  ui->listViewSamp->setModel(m_sampTypeModel);
  ui->listViewSamp->setSelectionMode(QAbstractItemView::SingleSelection);
  connect(ui->listViewSamp->selectionModel(),
          &QItemSelectionModel::selectionChanged, this,
          [this] { updateSampleRowActions(); });
}
void ItemPageWgt::updateSampleRowActions() {
  const auto &session = ItemEditSession::instance();
  const int count =
      session.hasItem() ? session.current().sampleTypes.size() : 0;
  ui->btnAddSt->setEnabled(count > 0 && count < m_sampTypeMax);
  const int row = ui->listViewSamp->currentIndex().row();
  ui->btnDelSt->setEnabled(count > 1 && row >= 0 && row < count);
}
void ItemPageWgt::refreshProjectTitles() {
  const auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return;
  for (int i = 0;
       i < ui->tabWidget->count() && i < session.current().subItems.size();
       ++i) {
    const auto name = session.current().subItems[i].name.trimmed();
    ui->tabWidget->setTabText(i,
                              name.isEmpty() ? tr("项目%1").arg(i + 1) : name);
  }
}
void ItemPageWgt::removeOrphanReferences(ItemPo &document) {
  const auto orphan = [&](const auto &entry) {
    return !findEntityById(document.subItems, entry.subItemId) ||
           !findEntityById(document.sampleTypes, entry.sampleTypeId);
  };
  document.bindings.erase(std::remove_if(document.bindings.begin(),
                                         document.bindings.end(), orphan),
                          document.bindings.end());
  document.measurements.erase(
      std::remove_if(document.measurements.begin(), document.measurements.end(),
                     [&](const RawDataPo &record) {
                       return !findEntityById(document.sampleTypes,
                                              record.sampleTypeId);
                     }),
      document.measurements.end());
}
void ItemPageWgt::on_cbbSubItemSize_currentIndexChanged(int index) {
  auto &session = ItemEditSession::instance();
  if (m_loading || !session.hasItem())
    return;
  auto candidate = session.current();
  TemporaryIdAllocator ids(candidate);
  const int count = qBound(1, index + 1, kMaxSubItems);
  while (candidate.subItems.size() < count) {
    SubItemPo sub{ids.next()};
    sub.name = QString("Item%1").arg(candidate.subItems.size() + 1);
    candidate.subItems.append(sub);
  }
  candidate.subItems.resize(count);
  removeOrphanReferences(candidate);
  publish(std::move(candidate), true);
}
void ItemPageWgt::on_cbbPeakSize_currentIndexChanged(int index) {
  auto &session = ItemEditSession::instance();
  if (m_loading || !session.hasItem())
    return;
  auto candidate = session.current();
  const int count = qBound(2, index + 2, m_peakMax);
  while (candidate.peaks.size() < count)
    candidate.peaks.append({PeakType(candidate.peaks.size()), 0, 100, 20});
  candidate.peaks.resize(count);
  if (publish(std::move(candidate), true))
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
  auto &session = ItemEditSession::instance();
  if (!session.hasItem() ||
      session.current().sampleTypes.size() >= m_sampTypeMax)
    return;
  auto candidate = session.current();
  TemporaryIdAllocator ids(candidate);
  for (const auto &entry : EnumMappings::allSampType()) {
    const auto type = SampType(entry.first);
    if (std::none_of(candidate.sampleTypes.cbegin(),
                     candidate.sampleTypes.cend(), [=](const auto &sample) {
                       return sample.sampleType == qint64(type);
                     })) {
      candidate.sampleTypes.append({ids.next(), type});
      break;
    }
  }
  if (publish(std::move(candidate), true))
    ui->listViewSamp->setCurrentIndex(
        m_sampTypeModel->index(session.current().sampleTypes.size() - 1, 0));
  updateSampleRowActions();
}
void ItemPageWgt::on_btnDelSt_clicked() {
  auto &session = ItemEditSession::instance();
  const int row = ui->listViewSamp->currentIndex().row();
  if (!session.hasItem() || row < 0 ||
      row >= session.current().sampleTypes.size() ||
      session.current().sampleTypes.size() <= 1)
    return;
  auto candidate = session.current();
  candidate.sampleTypes.removeAt(row);
  removeOrphanReferences(candidate);
  publish(std::move(candidate), true);
}
