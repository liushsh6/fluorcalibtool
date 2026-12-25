#include "ItemPageWgt.h"
#include "database/item/ItemValidation.h"
#include "database/show/EnumMappings.h"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "ui_ItemPageWgt.h"
#include "widgets/widget/ModuleEditGuard.h"
#include "widgets/widget/SubItemWgt.h"
#include "widgets/widget/delegate/ComboBoxDelegate.h"
#include "widgets/widget/delegate/SpinBoxDelegate.h"
#include <QHash>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QRegularExpressionValidator>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <algorithm>

ItemPageWgt::ItemPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::ItemPageWgt) {
  ui->setupUi(this);
  for (const auto &entry : EnumMappings::allPeakAlgor())
    ui->cbbPeakType->addItem(entry.second, entry.first);
  initUi();
  initTable();
  bindUiToItem();
  auto &session = ItemEditSession::instance();
  connect(&session, &ItemEditSession::itemChanged, this, [this] {
    if (!m_publishing)
      reload();
  });
  connect(&session, &ItemEditSession::signalDefinitionChanged, this,
          [this] { m_unsavedSignalChanges = true; });
  connect(&session, &ItemEditSession::committed, this, [this] {
    m_savedSignalChanges = m_savedSignalChanges || m_unsavedSignalChanges;
    m_unsavedSignalChanges = false;
  });
  reload();
}
ItemPageWgt::~ItemPageWgt() { delete ui; }
void ItemPageWgt::onEnter(EPageModel) {
  m_unsavedSignalChanges = false;
  m_savedSignalChanges = false;
  reload();
}
bool ItemPageWgt::onLeave(EPageModel) {
  if (!finishEditing(true))
    return false;

  const bool showRecalibrationNotice = m_savedSignalChanges;
  m_savedSignalChanges = false;
  m_unsavedSignalChanges = false;
  if (showRecalibrationNotice && ItemEditSession::instance().hasItem())
    QMessageBox::warning(this, tr("提示"),
                         tr("信号算法或参数已改变，请重新定标。"));
  return true;
}
bool ItemPageWgt::save() { return finishEditing(false); }
bool ItemPageWgt::finishEditing(bool leaving) {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return true;
  {
    // Flush metadata once below while still committing table delegates on blur.
    const QSignalBlocker codeBlocker(ui->letCode);
    const QSignalBlocker nameBlocker(ui->letName);
    const QSignalBlocker batchBlocker(ui->letBatch);
    finishActiveEditor(this);
  }
  QString error;
  flushEditors(&error);
  const bool finished = finishModuleEditing(
      this, error, session.isDirty() || m_pendingText || m_pendingPeaks,
      leaving);
  if (!finished && !error.isEmpty())
    focusInvalidInput();
  return finished;
}
void ItemPageWgt::giveUp() {
  m_pendingText = false;
  m_pendingPeaks = false;
  m_unsavedSignalChanges = false;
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
    reload(true);
  setItemDirty(ItemEditSession::instance().isDirty() || m_pendingText ||
               m_pendingPeaks);
  return accepted;
}
bool ItemPageWgt::flushEditors(QString *error, bool includePeaks) {
  m_invalidPath.clear();
  if (error)
    error->clear();
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return true;
  auto candidate = session.current();
  candidate.code = ui->letCode->text().trimmed();
  candidate.name = ui->letName->text().trimmed();
  candidate.batchNumber = ui->letBatch->text().trimmed();
  const bool applyPeaks = includePeaks && m_pendingPeaks;
  if (applyPeaks) {
    candidate.collectingPoints = ui->sbxColle->value();
    const int count = ui->cbbPeakSize->currentIndex() + 2;
    candidate.peaks.resize(count);
    for (int row = 0; row < count; ++row) {
      auto &peak = candidate.peaks[row];
      peak.peakType = qint64(PeakType(row));
      peak.startPos = m_peakModel->index(row, 0).data(Qt::EditRole).toInt();
      peak.endPos = m_peakModel->index(row, 1).data(Qt::EditRole).toInt();
      peak.number = m_peakModel->index(row, 2).data(Qt::EditRole).toInt();
    }
  }
  const auto validation =
      validateModuleInputs(candidate, ValidationModule::Project);
  if (!validation) {
    m_invalidPath = validation.errors.first().path;
    if (error)
      *error = validation.userMessage();
    return false;
  }
  QString duplicateError;
  const bool duplicate = ItemRepository::instance().exists(
      candidate.code, candidate.name, candidate.batchNumber, candidate.id,
      &duplicateError);
  if (duplicate || !duplicateError.isEmpty()) {
    m_invalidPath = "name";
    if (error)
      *error =
          duplicateError.isEmpty()
              ? tr("同批号下已存在相同项目名称或代号，请修改项目名称或代号。")
              : duplicateError;
    return false;
  }
  if (!publish(std::move(candidate))) {
    if (error)
      *error = toolTip();
    return false;
  }
  m_pendingText = false;
  if (applyPeaks) {
    m_pendingPeaks = false;
    emit peakRangesChanged();
  }
  setItemDirty(session.isDirty() || m_pendingPeaks);
  return true;
}
void ItemPageWgt::focusInvalidInput() {
  const QHash<QString, QWidget *> fields = {
      {"name", ui->letName},
      {"code", ui->letCode},
      {"batchNumber", ui->letBatch},
      {"expiration", ui->detExpire},
      {"deviceType", ui->cbbDevType},
      {"collectingPoints", ui->sbxColle},
      {"serialNumber", ui->sbxSerial},
      {"incubationTime", ui->sbxHatch},
      {"peakAlgor", ui->cbbPeakType},
      {"topPeakType", ui->cbbTopType},
      {"bottomPeakType", ui->cbbBottomType},
      {"topThreshold", ui->sbxTopThreshold},
      {"bottomThreshold", ui->sbxBottomThreshold},
      {"subItems", ui->cbbSubItemSize},
      {"sampleTypes", ui->listViewSamp},
      {"peaks", ui->tableView}};
  QWidget *editor = fields.value(m_invalidPath);
  const auto indexed =
      QRegularExpression(QStringLiteral("^(\\w+)\\[(\\d+)\\](?:\\.(\\w+))?"))
          .match(m_invalidPath);
  const auto collection = indexed.captured(1);
  const int row = indexed.captured(2).toInt();
  const auto field = indexed.captured(3);
  if (collection == "subItems" && row < ui->tabWidget->count()) {
    ui->tabWidget->setCurrentIndex(row);
    editor = m_subItemWgtVect[row]->findChild<QWidget *>(
        field == "name"      ? "letName"
        : field == "unit"    ? "letUnit"
        : field == "decimal" ? "cbbDecimal"
                             : "wgtCalcType");
  } else if (collection == "peaks") {
    const int column = field == "startPos" ? 0 : field == "endPos" ? 1 : 2;
    ui->tableView->setCurrentIndex(m_peakModel->index(row, column));
    editor = ui->tableView;
  } else if (collection == "sampleTypes") {
    ui->listViewSamp->setCurrentIndex(m_sampTypeModel->index(row, 0));
    editor = ui->listViewSamp;
  }
  if (editor) {
    editor->setFocus(Qt::OtherFocusReason);
    if (auto *line = qobject_cast<QLineEdit *>(editor))
      line->selectAll();
  }
}
bool ItemPageWgt::setPeakRange(int index, int start, int end) {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem() || index < 0 ||
      index >= ui->cbbPeakSize->currentIndex() + 2)
    return false;
  if (m_pendingPeaks) {
    if (start < 0 || start >= end || end > ui->sbxColle->value())
      return false;
    m_peakModel->setData(m_peakModel->index(index, 0), start);
    m_peakModel->setData(m_peakModel->index(index, 1), end);
    return true;
  }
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
  if (m_loading || !item || !ItemEditSession::instance().hasItem() ||
      ui->tableView->isRowHidden(item->row()))
    return;
  m_pendingPeaks = true;
  setValueChange();
}
void ItemPageWgt::onCollectingPointsChanged(int count) {
  if (m_loading || !ItemEditSession::instance().hasItem())
    return;
  m_peakDelegate->setMaximum(count);
  m_pendingPeaks = true;
  setValueChange();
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
      if (!m_loading) {
        m_pendingText = true;
        setValueChange();
      }
    });
    connect(editor, &QLineEdit::editingFinished, this, [this] {
      if (m_loading || !m_pendingText)
        return;
      QString error;
      if (!flushEditors(&error, false)) {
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
  bindBool(ui->cbxIsTop, &ItemPo::isToTop);
  bindBool(ui->cbxIsBootom, &ItemPo::isToBottom);
  bindEnum(ui->cbbDevType, &ItemPo::deviceType);
  connect(ui->cbbPeakType, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int value) {
            auto &session = ItemEditSession::instance();
            if (m_loading || !session.hasItem())
              return;
            auto next = session.current();
            next.peakAlgor = ui->cbbPeakType->itemData(value).toLongLong();
            if (!publish(std::move(next))) {
              reload(true);
              return;
            }
          });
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
void ItemPageWgt::reload(bool preservePeakEdits) {
  QScopedValueRollback<bool> loading(m_loading, true);
  if (!preservePeakEdits)
    m_pendingPeaks = false;
  auto &session = ItemEditSession::instance();
  setEnabled(session.hasItem());
  if (!session.hasItem())
    return;
  const auto &p = session.current();
  m_pendingText = false;
  // Preserve imported text so validation can report it without truncation.
  ui->letName->setMaxLength(qMax(ui->letName->maxLength(), p.name.size()));
  ui->letCode->setMaxLength(qMax(ui->letCode->maxLength(), p.code.size()));
  ui->letBatch->setMaxLength(
      qMax(ui->letBatch->maxLength(), p.batchNumber.size()));
  ui->cbbDevType->setCurrentIndex(int(p.deviceType));
  ui->letCode->setText(p.code);
  ui->letName->setText(p.name);
  ui->letBatch->setText(p.batchNumber);
  ui->sbxSerial->setValue(int(p.serialNumber));
  ui->detExpire->setDate(p.expiration);
  if (!m_pendingPeaks)
    ui->sbxColle->setValue(p.collectingPoints);
  ui->cbbPeakType->setCurrentIndex(ui->cbbPeakType->findData(int(p.peakAlgor)));
  ui->sbxHatch->setValue(int(p.incubationTime));
  ui->cbxIsTop->setChecked(p.isToTop);
  ui->sbxTopThreshold->setValue(int(p.topThreshold));
  ui->cbbTopType->setCurrentIndex(int(p.topPeakType));
  ui->cbxIsBootom->setChecked(p.isToBottom);
  ui->sbxBottomThreshold->setValue(int(p.bottomThreshold));
  ui->cbbBottomType->setCurrentIndex(int(p.bottomPeakType));
  on_cbxIsTop_clicked(p.isToTop);
  on_cbxIsBootom_clicked(p.isToBottom);
  if (!m_pendingPeaks) {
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
  }
  reloadSampleTypes(ui->listViewSamp->currentIndex().row());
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
}
void ItemPageWgt::initUi() {
  const QRegularExpression ascii("^[A-Za-z0-9_-]+$");
  const QRegularExpression unicode(QStringLiteral("^[\\p{L}\\p{N}_/-]+$"));
  ui->letBatch->setValidator(new QRegularExpressionValidator(ascii, this));
  ui->letCode->setValidator(new QRegularExpressionValidator(ascii, this));
  // ui->letName->setValidator(new QRegularExpressionValidator(unicode, this));

  QRegularExpression re_with_cn_empty(
      QStringLiteral("^[\\p{L}\\p{N}_/-](?:[\\p{L}\\p{N}_/"
                     "\\x{0020}\\x{3000}-]*[\\p{L}\\p{N}_/-])?$"),
      QRegularExpression::UseUnicodePropertiesOption);
  ui->letName->setValidator(
      new QRegularExpressionValidator(re_with_cn_empty, this));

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
void ItemPageWgt::reloadSampleTypes(int selectedRow) {
  QScopedValueRollback<bool> loading(m_loading, true);
  const auto &samples = ItemEditSession::instance().current().sampleTypes;
  for (int row = 0; row < m_sampTypeMax; ++row) {
    ui->listViewSamp->setRowHidden(row, row >= samples.size());
    if (row < samples.size())
      m_sampTypeModel->setData(m_sampTypeModel->index(row, 0),
                               int(samples[row].sampleType));
  }
  if (!samples.isEmpty())
    ui->listViewSamp->setCurrentIndex(
        m_sampTypeModel->index(qBound(0, selectedRow, samples.size() - 1), 0));
  updateSampleRowActions();
}
void ItemPageWgt::updateSampleRowActions() {
  const auto &session = ItemEditSession::instance();
  const int count =
      session.hasItem() ? session.current().sampleTypes.size() : 0;
  ui->btnAddSt->setEnabled(count > 0 && count < m_sampTypeMax);
  const int row = ui->listViewSamp->currentIndex().row();
  ui->btnDelSt->setEnabled(count > 1 && row >= 0 && row < count);
  ui->btnMoveStUp->setEnabled(row > 0 && row < count);
  ui->btnMoveStDown->setEnabled(row >= 0 && row + 1 < count);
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
  if (m_loading || !ItemEditSession::instance().hasItem())
    return;
  const int count = qBound(2, index + 2, m_peakMax);
  {
    QScopedValueRollback<bool> loading(m_loading, true);
    for (int row = 0; row < m_peakMax; ++row) {
      if (row < count && ui->tableView->isRowHidden(row)) {
        m_peakModel->setData(m_peakModel->index(row, 0), 0);
        m_peakModel->setData(m_peakModel->index(row, 1), 100);
        m_peakModel->setData(m_peakModel->index(row, 2), 20);
      }
      ui->tableView->setRowHidden(row, row >= count);
    }
  }
  m_pendingPeaks = true;
  setValueChange();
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
void ItemPageWgt::on_btnMoveStUp_clicked() { moveSampleType(-1); }
void ItemPageWgt::on_btnMoveStDown_clicked() { moveSampleType(1); }
void ItemPageWgt::moveSampleType(int offset) {
  auto &session = ItemEditSession::instance();
  if (m_loading || !session.hasItem())
    return;
  const int row = ui->listViewSamp->currentIndex().row();
  const int target = row + offset;
  const int count = session.current().sampleTypes.size();
  if (row < 0 || row >= count || target < 0 || target >= count)
    return;
  auto candidate = session.current();
  candidate.sampleTypes.move(row, target);
  if (publish(std::move(candidate)))
    reloadSampleTypes(target);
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
