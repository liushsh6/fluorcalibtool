#include "CalibrationConfigDlg.hpp"
#include "ui_CalibrationConfigDlg.h"

#include "database/po/FittingPo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "database/show/PoEnumMappings.h"
#include "widgets/widget/ListRowActions.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPair>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QtGlobal>
#include <cmath>

namespace calibration_ui {
namespace {
QString tr(const char *source) {
  return QCoreApplication::translate("CalibrationConfigDlg", source);
}

template <typename Ptr> bool same(const Ptr &a, const Ptr &b) {
  return a && b && (a == b ||
          (a->m_id > 0 && b->m_id > 0 && a->m_id == b->m_id));
}

// Keep unfinished edits as text when switching between configurations.
// Validation takes place before updating any persistent objects.
struct RangeDraft {
  QString min;
  QString max;
  QString label;
  bool normal = false;
  RangePtr original;
};

struct ProfileDraft {
  RangeProfilePtr original;
  QString name;
  QVector<RangeDraft> ranges;
  bool active = true;
};

struct BindingDraft {
  SubItemPtr sub;
  SampTypePtr sample;
  BindingPtr original;
  FittingPtr fit;
  int rangeProfile = -1;
};

QVector<RangeDraft> defaultRanges() {
  QVector<RangeDraft> result;
  for (int i = 0; i < 6; ++i)
    result.append({QString::number(i * 10), QString::number((i + 1) * 10),
                   QString(), i == 0});
  return result;
}

bool validProfiles(const QVector<ProfileDraft> &profiles) {
  QStringList names;
  for (const auto &profile : profiles) {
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
} // namespace

bool editConfiguration(const ItemPtr &item,
                       BindingPtrVect &deletedBindings,
                       RangeProfilePtrVect &deletedProfiles,
                       RangePtrVect &deletedRanges,
                       QWidget *parent) {
  if (!item) return false;

  QVector<ProfileDraft> profiles;
  profiles.reserve(item->m_rangeProfilePtrVect.size());
  for (const auto &profile : item->m_rangeProfilePtrVect) {
    if (!profile) continue;
    ProfileDraft draft;
    draft.original = profile;
    draft.name = profile->m_name;
    for (const auto &range : profile->m_rangePtrVect)
      if (range)
        draft.ranges.append({QString::number(range->m_minValue, 'g', 12),
                             QString::number(range->m_maxValue, 'g', 12),
                             range->m_label, range->m_isNormal, range});
    profiles.append(draft);
  }
  // Fresh items start with the original six ten-unit ranges.
  // They are only persisted if the user saves this dialog.
  if (profiles.isEmpty())
    profiles.append({RangeProfilePtr(), tr("默认参考范围"), defaultRanges(), true});

  QVector<BindingDraft> bindings;
  for (const auto &sub : item->m_subItemPtrVect) {
    if (!sub) continue;
    for (const auto &sample : item->m_sampTypePtrVect) {
      if (!sample) continue;
      BindingDraft draft;
      draft.sub = sub;
      draft.sample = sample;
      for (const auto &existing : item->m_bindingPtrVect) {
        if (!existing || !same(existing->m_subItemPtr, sub) ||
            !same(existing->m_sampTypePtr, sample))
          continue;
        draft.original = existing;
        draft.fit = existing->m_fittingPtr;
        for (int i = 0; i < profiles.size(); ++i)
          if (same(profiles.at(i).original, existing->m_rangeProfilePtr)) {
            draft.rangeProfile = i;
            break;
          }
        break;
      }
      bindings.append(draft);
    }
  }

  QDialog dlg(parent);
  Ui::CalibrationConfigDlg ui;
  ui.setupUi(&dlg);
  ui.tabs->setCurrentWidget(ui.tabBindings);

  auto *bindingTable = ui.bindingMatrix;
  bindingTable->setRowCount(bindings.size());
  bindingTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  bindingTable->verticalHeader()->setDefaultSectionSize(34);
  ui.rangeRows->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  ui.rangeRows->verticalHeader()->setDefaultSectionSize(32);
  ui.rangeRows->setSelectionBehavior(QAbstractItemView::SelectRows);
  ui.rangeRows->setSelectionMode(QAbstractItemView::SingleSelection);

  QVector<QComboBox *> rangeCombos;
  for (int i = 0; i < bindings.size(); ++i) {
    auto &draft = bindings[i];
    auto *sub = new QTableWidgetItem(draft.sub->m_name);
    auto *sample = new QTableWidgetItem(
        EnumMappings::toText(draft.sample->m_sampType));
    sub->setFlags(Qt::ItemIsEnabled);
    sample->setFlags(Qt::ItemIsEnabled);
    bindingTable->setItem(i, 0, sub);
    bindingTable->setItem(i, 1, sample);

    auto *fit = new QComboBox(bindingTable);
    fit->addItem(tr("未选择"), -1);
    int fitRow = 0;
    for (int j = 0; j < item->m_fittingPtrVect.size(); ++j) {
      if (!item->m_fittingPtrVect.at(j)) continue;
      fit->addItem(item->m_fittingPtrVect.at(j)->m_name, j);
      if (same(draft.fit, item->m_fittingPtrVect.at(j)))
        fitRow = fit->count() - 1;
    }
    fit->setCurrentIndex(fitRow);
    bindingTable->setCellWidget(i, 2, fit);
    QObject::connect(fit, qOverload<int>(&QComboBox::currentIndexChanged),
                     &dlg, [&, i, fit](int) {
      const int index = fit->currentData().toInt();
      bindings[i].fit = index >= 0 && index < item->m_fittingPtrVect.size()
                            ? item->m_fittingPtrVect.at(index)
                            : FittingPtr();
    });

    auto *range = new QComboBox(bindingTable);
    bindingTable->setCellWidget(i, 3, range);
    rangeCombos.append(range);
    QObject::connect(range, qOverload<int>(&QComboBox::currentIndexChanged),
                     &dlg, [&, i, range](int) {
      bindings[i].rangeProfile = range->currentData().toInt();
    });
  }

  auto selectedProfile = [&]() -> int {
    const auto *current = ui.referenceRangeLibrary->currentItem();
    return current && current->isSelected()
               ? current->data(Qt::UserRole).toInt() : -1;
  };

  auto updateRowActions = [&] {
    const int index = selectedProfile();
    const bool enabled = index >= 0 && index < profiles.size();
    ui.btnAddRow->setEnabled(enabled && profiles.at(index).ranges.size() < 6);
    ui.btnRemoveRow->setEnabled(
        enabled && profiles.at(index).ranges.size() > 1 &&
        ListRowActions::selectedRow(ui.rangeRows) >= 0);
    ui.btnDeleteProfile->setEnabled(enabled);
    int count = 0;
    for (const auto &profile : profiles)
      if (profile.active) ++count;
    ui.btnAddProfile->setEnabled(count < 30);
  };

  auto showProfile = [&] {
    const int index = selectedProfile();
    const bool enabled = index >= 0 && index < profiles.size();
    ui.editProfileName->setEnabled(enabled);
    ui.rangeRows->setEnabled(enabled);

    const QSignalBlocker nameBlocker(ui.editProfileName);
    const QSignalBlocker tableBlocker(ui.rangeRows);
    ui.editProfileName->setText(enabled ? profiles.at(index).name : QString());
    ui.rangeRows->setRowCount(0);
    if (!enabled) {
      updateRowActions();
      return;
    }
    for (const auto &value : profiles.at(index).ranges) {
      const int row = ui.rangeRows->rowCount();
      ui.rangeRows->insertRow(row);
      ui.rangeRows->setItem(row, 0, new QTableWidgetItem(value.min));
      ui.rangeRows->setItem(row, 1, new QTableWidgetItem(value.max));
      ui.rangeRows->setItem(row, 2, new QTableWidgetItem(value.label));
      auto *normal = new QTableWidgetItem;
      normal->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                       Qt::ItemIsUserCheckable);
      normal->setCheckState(value.normal ? Qt::Checked : Qt::Unchecked);
      ui.rangeRows->setItem(row, 3, normal);
    }
    if (ui.rangeRows->rowCount())
      ListRowActions::selectRow(ui.rangeRows, 0);
    updateRowActions();
  };

  auto refreshRangeCombos = [&] {
    for (int i = 0; i < rangeCombos.size(); ++i) {
      auto *combo = rangeCombos.at(i);
      const QSignalBlocker blocker(combo);
      combo->clear();
      combo->addItem(tr("未选择"), -1);
      int selected = 0;
      for (int j = 0; j < profiles.size(); ++j) {
        if (!profiles.at(j).active) continue;
        combo->addItem(profiles.at(j).name, j);
        if (j == bindings.at(i).rangeProfile)
          selected = combo->count() - 1;
      }
      combo->setCurrentIndex(selected);
    }
  };

  auto refreshProfiles = [&](int wantedIndex) {
    const QSignalBlocker blocker(ui.referenceRangeLibrary);
    ui.referenceRangeLibrary->clear();
    int wantedRow = -1;
    for (int i = 0; i < profiles.size(); ++i) {
      if (!profiles.at(i).active) continue;
      auto *entry = new QListWidgetItem(profiles.at(i).name,
                                       ui.referenceRangeLibrary);
      entry->setData(Qt::UserRole, i);
      if (i == wantedIndex) wantedRow = ui.referenceRangeLibrary->count() - 1;
    }
    if (wantedRow < 0 && ui.referenceRangeLibrary->count())
      wantedRow = 0;
    if (wantedRow >= 0)
      ListRowActions::selectRow(ui.referenceRangeLibrary, wantedRow);
    showProfile();
    refreshRangeCombos();
  };

  QObject::connect(ui.referenceRangeLibrary, &QListWidget::itemSelectionChanged,
                   &dlg, [&] { showProfile(); });
  QObject::connect(ui.rangeRows->selectionModel(),
                   &QItemSelectionModel::selectionChanged,
                   &dlg, [&] { updateRowActions(); });
  QObject::connect(ui.editProfileName, &QLineEdit::textChanged,
                   &dlg, [&](const QString &text) {
    const int index = selectedProfile();
    if (index < 0) return;
    profiles[index].name = text;
    if (auto *entry = ui.referenceRangeLibrary->currentItem())
      entry->setText(text);
  });
  QObject::connect(ui.editProfileName, &QLineEdit::editingFinished,
                   &dlg, [&] { refreshRangeCombos(); });
  QObject::connect(ui.rangeRows, &QTableWidget::itemChanged,
                   &dlg, [&](QTableWidgetItem *cell) {
    const int index = selectedProfile();
    if (index < 0 || !cell || cell->row() < 0 ||
        cell->row() >= profiles[index].ranges.size()) return;
    auto &range = profiles[index].ranges[cell->row()];
    switch (cell->column()) {
      case 0: range.min = cell->text(); break;
      case 1: range.max = cell->text(); break;
      case 2: range.label = cell->text(); break;
      case 3: range.normal = cell->checkState() == Qt::Checked; break;
      default: break;
    }
  });

  QObject::connect(ui.btnAddProfile, &QPushButton::clicked, &dlg, [&] {
    int active = 0;
    for (const auto &profile : profiles) if (profile.active) ++active;
    if (active >= 30) {
      QMessageBox::warning(&dlg, tr("超出上限"),
                           tr("参考范围配置数量不得超过30个。"));
      return;
    }
    int serial = active + 1;
    QString name;
    bool unique = false;
    do {
      name = tr("范围 %1").arg(serial++);
      unique = true;
      for (const auto &profile : profiles)
        if (profile.active && profile.name == name) unique = false;
    } while (!unique);
    profiles.append({RangeProfilePtr(), name, defaultRanges(), true});
    refreshProfiles(profiles.size() - 1);
    ui.editProfileName->setFocus();
    ui.editProfileName->selectAll();
  });
  QObject::connect(ui.btnDeleteProfile, &QPushButton::clicked, &dlg, [&] {
    const int index = selectedProfile();
    if (index < 0) return;
    for (const auto &binding : bindings)
      if (binding.rangeProfile == index) {
        QMessageBox::warning(&dlg, tr("配置仍被引用"),
                             tr("请先将使用该配置的组合切换到其他参考范围。"));
        return;
      }
    profiles[index].active = false;
    refreshProfiles(index);
  });
  QObject::connect(ui.btnAddRow, &QPushButton::clicked, &dlg, [&] {
    const int index = selectedProfile();
    if (index < 0 || profiles[index].ranges.size() >= 6) return;
    const int row = profiles[index].ranges.size();
    // Append after the preceding interval to avoid introducing overlap.
    bool valid = false;
    const double low = profiles[index].ranges.last().max.toDouble(&valid);
    const RangeDraft value{
        valid ? QString::number(low, 'g', 12) : QStringLiteral("0"),
        valid ? QString::number(low + 10.0, 'g', 12) : QStringLiteral("100"),
        QString(), false, RangePtr()};
    profiles[index].ranges.append(value);
    showProfile();
    ListRowActions::selectRow(ui.rangeRows, row);
  });
  QObject::connect(ui.btnRemoveRow, &QPushButton::clicked, &dlg, [&] {
    const int index = selectedProfile();
    const int row = ListRowActions::selectedRow(ui.rangeRows);
    if (index < 0 || row < 0 || row >= profiles[index].ranges.size() ||
        profiles[index].ranges.size() <= 1) return;
    auto &rows = profiles[index].ranges;
    rows.removeAt(row);
    bool hasNormal = false;
    for (const auto &range : rows) if (range.normal) hasNormal = true;
    if (!hasNormal) rows[0].normal = true;
    showProfile();
    ListRowActions::selectRow(ui.rangeRows, qMin(row, rows.size() - 1));
  });

  refreshProfiles(0);

  QObject::connect(ui.buttonBox, &QDialogButtonBox::accepted, &dlg, [&] {
    if (!validProfiles(profiles)) {
      QMessageBox::warning(
          &dlg, tr("参考范围配置无效"),
          tr("配置名称必须唯一。每份配置须有1至6个互不重叠的有效区间，"
             "至少一个正常范围，且标签不超过10字节。"));
      ui.tabs->setCurrentWidget(ui.tabRanges);
      return;
    }
    for (const auto &binding : bindings) {
      if (binding.rangeProfile >= 0 &&
          (binding.rangeProfile >= profiles.size() ||
           !profiles.at(binding.rangeProfile).active)) {
        QMessageBox::warning(&dlg, tr("参考范围配置无效"),
                             tr("所选择的参考范围配置已被删除。"));
        ui.tabs->setCurrentWidget(ui.tabBindings);
        return;
      }
    }
    dlg.accept();
  });
  QObject::connect(ui.buttonBox, &QDialogButtonBox::rejected, &dlg,
                   &QDialog::reject);
  if (dlg.exec() != QDialog::Accepted) return false;

  // Apply only after all editable drafts have passed validation.
  QVector<RangeProfilePtr> resolved(profiles.size());
  for (int index = 0; index < profiles.size(); ++index) {
    const auto &draft = profiles.at(index);
    if (!draft.active) {
      if (draft.original) {
        item->m_rangeProfilePtrVect.removeOne(draft.original);
        if (draft.original->m_id > 0) deletedProfiles.append(draft.original);
      }
      continue;
    }
    RangeProfilePtr profile = draft.original;
    if (!profile) {
      profile = QSharedPointer<RangeProfilePo>::create();
      profile->m_id = -1;
      item->m_rangeProfilePtrVect.append(profile);
    }
    profile->m_itemPtr = item;
    profile->m_name = draft.name.trimmed();
    // Preserve the identity of surviving rows when deleting from the middle.
    // The old positional resize/takeLast approach reassigned data to wrong IDs.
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
        deletedRanges.append(range);
    profile->m_rangePtrVect = updated;
    resolved[index] = profile;
  }

  for (const auto &draft : bindings) {
    auto binding = draft.original;
    // Either selection may be saved alone; a cell with neither has no row.
    if (!draft.fit && draft.rangeProfile < 0) {
      if (binding) {
        item->m_bindingPtrVect.removeOne(binding);
        if (binding->m_id > 0) deletedBindings.append(binding);
      }
      continue;
    }
    if (!binding) {
      binding = QSharedPointer<BindingPo>::create();
      binding->m_id = -1;
      item->m_bindingPtrVect.append(binding);
    }
    binding->m_itemPtr = item;
    binding->m_subItemPtr = draft.sub;
    binding->m_sampTypePtr = draft.sample;
    binding->m_fittingPtr = draft.fit;
    binding->m_rangeProfilePtr = draft.rangeProfile >= 0
                                     ? resolved.at(draft.rangeProfile)
                                     : RangeProfilePtr();
  }
  return true;
}
} // namespace calibration_ui
