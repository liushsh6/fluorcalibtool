#include "CalibrationConfigDlg.h"
#include "ui_CalibrationConfigDlg.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPair>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>

#include <cmath>

#include "database/po/FittingPo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "database/show/PoEnumMappings.h"

namespace {
template <typename Ptr>
bool sameEntity(const Ptr &a, const Ptr &b) {
  return a && b &&
         (a == b || (a->m_id > 0 && b->m_id > 0 && a->m_id == b->m_id));
}
} // namespace

CalibrationConfigDlg::CalibrationConfigDlg(
    const ItemPtr &item, BindingPtrVect &deletedBindings,
    RangeProfilePtrVect &deletedProfiles, RangePtrVect &deletedRanges,
    QWidget *parent)
    : QDialog(parent),
      ui(new Ui::CalibrationConfigDlg),
      m_item(item),
      m_deletedBindings(deletedBindings),
      m_deletedProfiles(deletedProfiles),
      m_deletedRanges(deletedRanges) {
  ui->setupUi(this);
  loadDrafts();

  ui->tabs->setCurrentWidget(ui->tabBindings);
  ui->rangeRows->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  ui->rangeRows->verticalHeader()->setDefaultSectionSize(32);
  ui->rangeRows->setSelectionBehavior(QAbstractItemView::SelectRows);
  ui->rangeRows->setSelectionMode(QAbstractItemView::SingleSelection);
  ui->referenceRangeLibrary->setSelectionMode(QAbstractItemView::SingleSelection);

  initializeBindingTable();

  connect(ui->referenceRangeLibrary, &QListWidget::itemSelectionChanged,
          this, &CalibrationConfigDlg::showProfile);
  connect(ui->rangeRows->selectionModel(),
          &QItemSelectionModel::selectionChanged,
          this, &CalibrationConfigDlg::updateRowActions);
  connect(ui->editProfileName, &QLineEdit::textChanged,
          this, &CalibrationConfigDlg::onProfileNameChanged);
  connect(ui->editProfileName, &QLineEdit::editingFinished,
          this, &CalibrationConfigDlg::refreshRangeCombos);
  connect(ui->rangeRows, &QTableWidget::itemChanged,
          this, &CalibrationConfigDlg::onRangeCellChanged);
  connect(ui->buttonBox, &QDialogButtonBox::accepted,
          this, &CalibrationConfigDlg::accept);
  connect(ui->buttonBox, &QDialogButtonBox::rejected,
          this, &QDialog::reject);

  refreshProfiles(0);
}

CalibrationConfigDlg::~CalibrationConfigDlg() {
  delete ui;
}

QVector<CalibrationConfigDlg::RangeDraft> CalibrationConfigDlg::defaultRanges() {
  QVector<RangeDraft> ranges;
  for (int i = 0; i < 6; ++i)
    ranges.append({QString::number(i * 10), QString::number((i + 1) * 10),
                   QString(), i == 0, RangePtr()});
  return ranges;
}

void CalibrationConfigDlg::loadDrafts() {
  if (!m_item) return;
  m_profiles.reserve(m_item->m_rangeProfilePtrVect.size());
  for (const auto &profile : m_item->m_rangeProfilePtrVect) {
    if (!profile) continue;
    ProfileDraft draft;
    draft.original = profile;
    draft.name = profile->m_name;
    for (const auto &range : profile->m_rangePtrVect) {
      if (!range) continue;
      draft.ranges.append({QString::number(range->m_minValue, 'g', 12),
                           QString::number(range->m_maxValue, 'g', 12),
                           range->m_label, range->m_isNormal, range});
    }
    m_profiles.append(draft);
  }
  if (m_profiles.isEmpty()) {
    m_profiles.append(
        {RangeProfilePtr(), tr("默认参考范围"), defaultRanges(), true});
  }

  for (const auto &sub : m_item->m_subItemPtrVect) {
    if (!sub) continue;
    for (const auto &sample : m_item->m_sampTypePtrVect) {
      if (!sample) continue;
      BindingDraft draft;
      draft.sub = sub;
      draft.sample = sample;
      for (const auto &existing : m_item->m_bindingPtrVect) {
        if (!existing ||
            !sameEntity(existing->m_subItemPtr, sub) ||
            !sameEntity(existing->m_sampTypePtr, sample))
          continue;
        draft.original = existing;
        draft.fit = existing->m_fittingPtr;
        for (int i = 0; i < m_profiles.size(); ++i) {
          if (sameEntity(m_profiles[i].original, existing->m_rangeProfilePtr)) {
            draft.rangeProfile = i;
            break;
          }
        }
        break;
      }
      m_bindings.append(draft);
    }
  }
}

void CalibrationConfigDlg::initializeBindingTable() {
  auto *table = ui->bindingMatrix;
  table->setRowCount(m_bindings.size());
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->verticalHeader()->setDefaultSectionSize(34);

  for (int i = 0; i < m_bindings.size(); ++i) {
    const auto &draft = m_bindings.at(i);
    auto *sub = new QTableWidgetItem(draft.sub->m_name);
    auto *sample = new QTableWidgetItem(
        EnumMappings::toText(draft.sample->m_sampType));
    sub->setFlags(Qt::ItemIsEnabled);
    sample->setFlags(Qt::ItemIsEnabled);
    table->setItem(i, 0, sub);
    table->setItem(i, 1, sample);

    auto *fit = new QComboBox(table);
    fit->addItem(tr("未选择"), -1);
    int selected = 0;
    for (int j = 0; j < m_item->m_fittingPtrVect.size(); ++j) {
      const auto &candidate = m_item->m_fittingPtrVect.at(j);
      if (!candidate) continue;
      fit->addItem(candidate->m_name, j);
      if (sameEntity(draft.fit, candidate))
        selected = fit->count() - 1;
    }
    fit->setCurrentIndex(selected);
    table->setCellWidget(i, 2, fit);
    connect(fit, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, i, fit](int) {
      const int index = fit->currentData().toInt();
      m_bindings[i].fit =
          index >= 0 && index < m_item->m_fittingPtrVect.size()
              ? m_item->m_fittingPtrVect.at(index) : FittingPtr();
    });

    auto *range = new QComboBox(table);
    table->setCellWidget(i, 3, range);
    m_rangeCombos.append(range);
    connect(range, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, i, range](int) {
      m_bindings[i].rangeProfile = range->currentData().toInt();
    });
  }
}

int CalibrationConfigDlg::selectedProfile() const {
  const auto *current = ui->referenceRangeLibrary->currentItem();
  return current && current->isSelected()
             ? current->data(Qt::UserRole).toInt() : -1;
}

int CalibrationConfigDlg::selectedRangeRow() const {
  const auto selection = ui->rangeRows->selectionModel()->selectedRows();
  return selection.isEmpty() ? -1 : selection.first().row();
}

void CalibrationConfigDlg::updateRowActions() {
  const int index = selectedProfile();
  const bool enabled = index >= 0 && index < m_profiles.size();
  ui->btnAddRow->setEnabled(
      enabled && m_profiles.at(index).ranges.size() < 6);
  ui->btnRemoveRow->setEnabled(
      enabled && m_profiles.at(index).ranges.size() > 1 &&
      selectedRangeRow() >= 0);
  ui->btnDeleteProfile->setEnabled(enabled);
  int active = 0;
  for (const auto &profile : m_profiles)
    if (profile.active) ++active;
  ui->btnAddProfile->setEnabled(active < 30);
}

void CalibrationConfigDlg::showProfile() {
  const int index = selectedProfile();
  const bool enabled = index >= 0 && index < m_profiles.size();
  ui->editProfileName->setEnabled(enabled);
  ui->rangeRows->setEnabled(enabled);

  const QSignalBlocker nameBlocker(ui->editProfileName);
  const QSignalBlocker tableBlocker(ui->rangeRows);
  ui->editProfileName->setText(
      enabled ? m_profiles.at(index).name : QString());
  ui->rangeRows->setRowCount(0);
  if (enabled) {
    for (const auto &value : m_profiles.at(index).ranges) {
      const int row = ui->rangeRows->rowCount();
      ui->rangeRows->insertRow(row);
      ui->rangeRows->setItem(row, 0, new QTableWidgetItem(value.min));
      ui->rangeRows->setItem(row, 1, new QTableWidgetItem(value.max));
      ui->rangeRows->setItem(row, 2, new QTableWidgetItem(value.label));
      auto *normal = new QTableWidgetItem;
      normal->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                       Qt::ItemIsUserCheckable);
      normal->setCheckState(value.normal ? Qt::Checked : Qt::Unchecked);
      ui->rangeRows->setItem(row, 3, normal);
    }
    if (ui->rangeRows->rowCount())
      ui->rangeRows->selectRow(0);
  }
  updateRowActions();
}

void CalibrationConfigDlg::refreshRangeCombos() {
  for (int i = 0; i < m_rangeCombos.size(); ++i) {
    auto *combo = m_rangeCombos.at(i);
    const QSignalBlocker blocker(combo);
    combo->clear();
    combo->addItem(tr("未选择"), -1);
    int selected = 0;
    for (int j = 0; j < m_profiles.size(); ++j) {
      if (!m_profiles.at(j).active) continue;
      combo->addItem(m_profiles.at(j).name, j);
      if (j == m_bindings.at(i).rangeProfile)
        selected = combo->count() - 1;
    }
    combo->setCurrentIndex(selected);
  }
}

void CalibrationConfigDlg::refreshProfiles(int wantedIndex) {
  const QSignalBlocker blocker(ui->referenceRangeLibrary);
  ui->referenceRangeLibrary->clear();
  int selected = -1;
  for (int i = 0; i < m_profiles.size(); ++i) {
    if (!m_profiles.at(i).active) continue;
    auto *entry = new QListWidgetItem(
        m_profiles.at(i).name, ui->referenceRangeLibrary);
    entry->setData(Qt::UserRole, i);
    if (i == wantedIndex)
      selected = ui->referenceRangeLibrary->count() - 1;
  }
  if (selected < 0 && ui->referenceRangeLibrary->count())
    selected = 0;
  if (selected >= 0)
    ui->referenceRangeLibrary->setCurrentRow(
        selected, QItemSelectionModel::ClearAndSelect);
  showProfile();
  refreshRangeCombos();
}

void CalibrationConfigDlg::onProfileNameChanged(const QString &text) {
  const int index = selectedProfile();
  if (index < 0) return;
  m_profiles[index].name = text;
  if (auto *entry = ui->referenceRangeLibrary->currentItem())
    entry->setText(text);
}

void CalibrationConfigDlg::onRangeCellChanged(QTableWidgetItem *cell) {
  const int index = selectedProfile();
  if (index < 0 || !cell || cell->row() < 0 ||
      cell->row() >= m_profiles[index].ranges.size()) return;
  auto &range = m_profiles[index].ranges[cell->row()];
  switch (cell->column()) {
    case 0: range.min = cell->text(); break;
    case 1: range.max = cell->text(); break;
    case 2: range.label = cell->text(); break;
    case 3: range.normal = cell->checkState() == Qt::Checked; break;
    default: break;
  }
}

void CalibrationConfigDlg::on_btnAddProfile_clicked() {
  int active = 0;
  for (const auto &profile : m_profiles)
    if (profile.active) ++active;
  if (active >= 30) {
    QMessageBox::warning(this, tr("超出上限"),
                         tr("参考范围配置数量不得超过30个。"));
    return;
  }
  int serial = active + 1;
  QString name;
  bool unique = false;
  do {
    name = tr("范围 %1").arg(serial++);
    unique = true;
    for (const auto &profile : m_profiles)
      if (profile.active && profile.name == name) unique = false;
  } while (!unique);
  m_profiles.append({RangeProfilePtr(), name, defaultRanges(), true});
  refreshProfiles(m_profiles.size() - 1);
  ui->editProfileName->setFocus();
  ui->editProfileName->selectAll();
}

void CalibrationConfigDlg::on_btnDeleteProfile_clicked() {
  const int index = selectedProfile();
  if (index < 0) return;
  for (const auto &binding : m_bindings) {
    if (binding.rangeProfile == index) {
      QMessageBox::warning(
          this, tr("配置仍被引用"),
          tr("请先将使用该配置的组合切换到其他参考范围。"));
      return;
    }
  }
  m_profiles[index].active = false;
  refreshProfiles(index);
}

void CalibrationConfigDlg::on_btnAddRow_clicked() {
  const int index = selectedProfile();
  if (index < 0 || m_profiles[index].ranges.size() >= 6) return;
  const int row = m_profiles[index].ranges.size();
  bool valid = false;
  const double low = m_profiles[index].ranges.last().max.toDouble(&valid);
  m_profiles[index].ranges.append({
      valid ? QString::number(low, 'g', 12) : QStringLiteral("0"),
      valid ? QString::number(low + 10.0, 'g', 12) : QStringLiteral("100"),
      QString(), false, RangePtr()});
  showProfile();
  ui->rangeRows->selectRow(row);
}

void CalibrationConfigDlg::on_btnRemoveRow_clicked() {
  const int index = selectedProfile();
  const int row = selectedRangeRow();
  if (index < 0 || row < 0 ||
      row >= m_profiles[index].ranges.size() ||
      m_profiles[index].ranges.size() <= 1) return;
  auto &ranges = m_profiles[index].ranges;
  ranges.removeAt(row);
  bool hasNormal = false;
  for (const auto &range : ranges)
    if (range.normal) hasNormal = true;
  if (!hasNormal) ranges[0].normal = true;
  showProfile();
  ui->rangeRows->selectRow(qMin(row, ranges.size() - 1));
}

bool CalibrationConfigDlg::validProfiles() const {
  QStringList names;
  for (const auto &profile : m_profiles) {
    if (!profile.active) continue;
    const QString name = profile.name.trimmed();
    if (name.isEmpty() || names.contains(name) ||
        profile.ranges.isEmpty() || profile.ranges.size() > 6)
      return false;
    names.append(name);
    int normalCount = 0;
    QVector<QPair<double, double>> limits;
    for (const auto &range : profile.ranges) {
      bool minOk = false;
      bool maxOk = false;
      const double min = range.min.trimmed().toDouble(&minOk);
      const double max = range.max.trimmed().toDouble(&maxOk);
      if (!minOk || !maxOk || !std::isfinite(min) || !std::isfinite(max) ||
          !std::isfinite(static_cast<float>(min)) ||
          !std::isfinite(static_cast<float>(max)) || min >= max ||
          range.label.toUtf8().size() > 10)
        return false;
      limits.append(qMakePair(min, max));
      if (range.normal) ++normalCount;
    }
    if (normalCount < 1) return false;
    for (int i = 0; i < limits.size(); ++i)
      for (int j = i + 1; j < limits.size(); ++j)
        if (limits[i].first < limits[j].second &&
            limits[j].first < limits[i].second)
          return false;
  }
  return true;
}

bool CalibrationConfigDlg::validBindings() const {
  for (const auto &binding : m_bindings)
    if (binding.rangeProfile >= 0 &&
        (binding.rangeProfile >= m_profiles.size() ||
         !m_profiles.at(binding.rangeProfile).active))
      return false;
  return true;
}

void CalibrationConfigDlg::accept() {
  if (!validProfiles()) {
    QMessageBox::warning(
        this, tr("参考范围配置无效"),
        tr("配置名称必须唯一。每份配置须有1至6个互不重叠的有效区间，"
           "至少一个正常范围，且标签不超过10字节。"));
    ui->tabs->setCurrentWidget(ui->tabRanges);
    return;
  }
  if (!validBindings()) {
    QMessageBox::warning(this, tr("参考范围配置无效"),
                         tr("所选择的参考范围配置已被删除。"));
    ui->tabs->setCurrentWidget(ui->tabBindings);
    return;
  }
  applyDrafts();
  QDialog::accept();
}

void CalibrationConfigDlg::applyDrafts() {
  QVector<RangeProfilePtr> resolved(m_profiles.size());
  for (int index = 0; index < m_profiles.size(); ++index) {
    const auto &draft = m_profiles.at(index);
    if (!draft.active) {
      if (draft.original) {
        m_item->m_rangeProfilePtrVect.removeOne(draft.original);
        if (draft.original->m_id > 0)
          m_deletedProfiles.append(draft.original);
      }
      continue;
    }

    RangeProfilePtr profile = draft.original;
    if (!profile) {
      profile = QSharedPointer<RangeProfilePo>::create();
      profile->m_id = -1;
      m_item->m_rangeProfilePtrVect.append(profile);
    }
    profile->m_itemPtr = m_item;
    profile->m_name = draft.name.trimmed();

    RangePtrVect updated;
    updated.reserve(draft.ranges.size());
    for (const auto &entry : draft.ranges) {
      RangePtr range = entry.original;
      if (!range) {
        range = QSharedPointer<RangePo>::create();
        range->m_id = -1;
      }
      range->m_rangeProfilePtr = profile;
      range->m_minValue = static_cast<float>(entry.min.toDouble());
      range->m_maxValue = static_cast<float>(entry.max.toDouble());
      range->m_label = entry.label;
      range->m_isNormal = entry.normal;
      updated.append(range);
    }
    for (const auto &range : profile->m_rangePtrVect)
      if (range && !updated.contains(range) && range->m_id > 0)
        m_deletedRanges.append(range);
    profile->m_rangePtrVect = updated;
    resolved[index] = profile;
  }

  for (const auto &draft : m_bindings) {
    auto binding = draft.original;
    if (!draft.fit && draft.rangeProfile < 0) {
      if (binding) {
        m_item->m_bindingPtrVect.removeOne(binding);
        if (binding->m_id > 0)
          m_deletedBindings.append(binding);
      }
      continue;
    }
    if (!binding) {
      binding = QSharedPointer<BindingPo>::create();
      binding->m_id = -1;
      m_item->m_bindingPtrVect.append(binding);
    }
    binding->m_itemPtr = m_item;
    binding->m_subItemPtr = draft.sub;
    binding->m_sampTypePtr = draft.sample;
    binding->m_fittingPtr = draft.fit;
    binding->m_rangeProfilePtr = draft.rangeProfile >= 0
                                     ? resolved.at(draft.rangeProfile)
                                     : RangeProfilePtr();
  }
}
