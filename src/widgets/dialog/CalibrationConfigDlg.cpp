#include "CalibrationConfigDlg.hpp"

#include "database/po/FittingPo.h"
#include "database/po/NormalRange.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "database/show/PoEnumMappings.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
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

struct RangeDraft {
  double min = 0.0;
  double max = 100.0;
  QString label;
  bool normal = false;
  int resultCode = 0;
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

// Shared range editor. Exactly one radio button must be checked.
bool editRanges(QWidget *parent, QVector<RangeDraft> &draft) {
  QDialog dlg(parent);
  dlg.setWindowTitle(tr("编辑参考范围配置"));
  dlg.resize(680, 410);
  auto *layout = new QVBoxLayout(&dlg);
  auto *table = new QTableWidget(&dlg);
  table->setObjectName(QStringLiteral("rangeRows"));
  table->setColumnCount(5);
  table->setHorizontalHeaderLabels({tr("最小值"), tr("最大值"),
                                    tr("标签"), tr("正常范围"), tr("结论类别")});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  layout->addWidget(table);
  auto *radios = new QButtonGroup(&dlg);
  radios->setExclusive(true);
  auto append = [&](const RangeDraft &value) {
    const int row = table->rowCount();
    table->insertRow(row);
    table->setItem(row, 0, new QTableWidgetItem(QString::number(value.min, 'g', 12)));
    table->setItem(row, 1, new QTableWidgetItem(QString::number(value.max, 'g', 12)));
    table->setItem(row, 2, new QTableWidgetItem(value.label));
    auto *radio = new QRadioButton(table);
    radios->addButton(radio);
    radio->setChecked(value.normal);
    table->setCellWidget(row, 3, radio);
    auto *code = new QComboBox(table);
    code->addItem(tr("正常"), 0);
    code->addItem(tr("偏低"), 1);
    code->addItem(tr("偏高"), 2);
    code->addItem(tr("阴性"), 3);
    code->addItem(tr("阳性"), 4);
    code->addItem(tr("临界"), 5);
    code->addItem(tr("自定义"), 6);
    const int selected = code->findData(value.resultCode);
    code->setCurrentIndex(selected >= 0 ? selected : 6);
    table->setCellWidget(row, 4, code);
  };
  for (const auto &range : draft) append(range);
  if (table->rowCount() == 0) append({0, 100, QString(), true});

  auto *actions = new QHBoxLayout;
  auto *add = new QPushButton(tr("新增范围"), &dlg);
  auto *remove = new QPushButton(tr("删除选中范围"), &dlg);
  actions->addWidget(add);
  actions->addWidget(remove);
  layout->addLayout(actions);

  QObject::connect(add, &QPushButton::clicked, &dlg, [&] {
    if (table->rowCount() < 6) append({0, 100, QString(), false, 6});
  });
  QObject::connect(remove, &QPushButton::clicked, &dlg, [&] {
    const int row = table->currentRow();
    if (row < 0 || table->rowCount() <= 1) return;
    auto *radio = qobject_cast<QRadioButton *>(table->cellWidget(row, 3));
    if (radio) radios->removeButton(radio);
    table->removeRow(row);
    if (!radios->checkedButton() && table->rowCount()) {
      auto *first = qobject_cast<QRadioButton *>(table->cellWidget(0, 3));
      if (first) first->setChecked(true);
    }
  });

  auto *buttons = new QDialogButtonBox(
      QDialogButtonBox::Save | QDialogButtonBox::Cancel,
      Qt::Horizontal, &dlg);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
  while (dlg.exec() == QDialog::Accepted) {
    QVector<RangeDraft> next;
    bool valid = true;
    int normals = 0;
    for (int row = 0; row < table->rowCount(); ++row) {
      bool a = false, b = false;
      const double min = table->item(row, 0)->text().toDouble(&a);
      const double max = table->item(row, 1)->text().toDouble(&b);
      const QString label = table->item(row, 2)->text();
      const bool normal =
          qobject_cast<QRadioButton *>(table->cellWidget(row, 3))->isChecked();
      valid = valid && a && b && std::isfinite(min) && std::isfinite(max) &&
              std::isfinite(static_cast<float>(min)) &&
              std::isfinite(static_cast<float>(max)) && min < max &&
              label.toUtf8().size() <= 10;
      normals += normal ? 1 : 0;
      const auto *code = qobject_cast<QComboBox *>(table->cellWidget(row, 4));
      next.append({min, max, label, normal,
                   code ? code->currentData().toInt() : 6});
    }
    for (int i = 0; i < next.size(); ++i)
      for (int j = i + 1; j < next.size(); ++j)
        if (next[i].min < next[j].max && next[j].min < next[i].max)
          valid = false;
    if (valid && normals == 1 && !next.isEmpty()) {
      draft = next;
      return true;
    }
    QMessageBox::warning(&dlg, tr("参考范围无效"),
                         tr("最多六个有效区间，最小值须小于最大值，"
                            "标签最多10字节，并且恰好一个正常范围。"));
  }
  return false;
}

bool validProfiles(const QVector<ProfileDraft> &profiles) {
  QStringList names;
  for (const auto &profile : profiles) {
    if (!profile.active) continue;
    if (profile.name.trimmed().isEmpty() ||
        names.contains(profile.name.trimmed()) ||
        profile.ranges.isEmpty() || profile.ranges.size() > 6)
      return false;
    names.append(profile.name.trimmed());
    int normalCount = 0;
    for (const auto &range : profile.ranges) {
      normalCount += range.normal ? 1 : 0;
      if (!std::isfinite(range.min) || !std::isfinite(range.max) ||
          !std::isfinite(static_cast<float>(range.min)) ||
          !std::isfinite(static_cast<float>(range.max)) ||
          range.min >= range.max || range.label.toUtf8().size() > 10)
        return false;
    }
    if (normalCount != 1) return false;
    for (int i = 0; i < profile.ranges.size(); ++i)
      for (int j = i + 1; j < profile.ranges.size(); ++j)
        if (profile.ranges[i].min < profile.ranges[j].max &&
            profile.ranges[j].min < profile.ranges[i].max)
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

  QVector<ProfileDraft> ranges;
  ranges.reserve(item->m_rangeProfilePtrVect.size());
  for (const auto &profile : item->m_rangeProfilePtrVect) {
    if (!profile) continue;
    ProfileDraft draft;
    draft.original = profile;
    draft.name = profile->m_name;
    for (const auto &range : profile->m_rangePtrVect)
      if (range)
        draft.ranges.append({range->m_minValue, range->m_maxValue,
                             range->m_label, range->m_isNormal,
                             static_cast<int>(range->m_resultCode)});
    ranges.append(draft);
  }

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
        for (int i = 0; i < ranges.size(); ++i)
          if (same(ranges.at(i).original, existing->m_rangeProfilePtr)) {
            draft.rangeProfile = i;
            break;
          }
        break;
      }
      bindings.append(draft);
    }
  }

  QDialog dlg(parent);
  dlg.setWindowTitle(tr("参考范围库与拟合绑定"));
  dlg.resize(1000, 640);
  auto *layout = new QVBoxLayout(&dlg);
  auto *tabs = new QTabWidget(&dlg);
  layout->addWidget(tabs);

  auto *libraryTab = new QWidget(tabs);
  auto *libraryLayout = new QVBoxLayout(libraryTab);
  libraryLayout->addWidget(new QLabel(
      tr("同一份参考范围配置可被任意数量的项目和样本类型共享。"), libraryTab));
  auto *rangeList = new QListWidget(libraryTab);
  rangeList->setObjectName(QStringLiteral("referenceRangeLibrary"));
  libraryLayout->addWidget(rangeList);
  auto *libraryActions = new QHBoxLayout;
  auto *addRange = new QPushButton(tr("新增配置"), libraryTab);
  auto *renameRange = new QPushButton(tr("重命名"), libraryTab);
  auto *editRange = new QPushButton(tr("编辑区间"), libraryTab);
  auto *deleteRange = new QPushButton(tr("删除配置"), libraryTab);
  for (auto *button : {addRange, renameRange, editRange, deleteRange})
    libraryActions->addWidget(button);
  libraryLayout->addLayout(libraryActions);
  tabs->addTab(libraryTab, tr("参考范围库"));

  auto *bindingTab = new QWidget(tabs);
  auto *bindingLayout = new QVBoxLayout(bindingTab);
  bindingLayout->addWidget(new QLabel(
      tr("每个组合分别选择拟合曲线与参考范围配置；两者都选择后才算已绑定。"),
      bindingTab));
  auto *table = new QTableWidget(bindings.size(), 4, bindingTab);
  table->setObjectName(QStringLiteral("bindingMatrix"));
  table->setHorizontalHeaderLabels({tr("检测项目"), tr("样本类型"),
                                     tr("拟合曲线"), tr("参考范围配置")});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->verticalHeader()->setDefaultSectionSize(36);
  bindingLayout->addWidget(table);
  tabs->addTab(bindingTab, tr("组合绑定"));

  QVector<QComboBox *> rangeCombos;
  for (int i = 0; i < bindings.size(); ++i) {
    auto &draft = bindings[i];
    auto *sub = new QTableWidgetItem(draft.sub->m_name);
    auto *sample = new QTableWidgetItem(
        EnumMappings::toText(draft.sample->m_sampType));
    sub->setFlags(Qt::ItemIsEnabled);
    sample->setFlags(Qt::ItemIsEnabled);
    table->setItem(i, 0, sub);
    table->setItem(i, 1, sample);

    auto *fit = new QComboBox(table);
    fit->addItem(tr("未选择"), -1);
    int fitRow = 0;
    for (int j = 0; j < item->m_fittingPtrVect.size(); ++j) {
      if (!item->m_fittingPtrVect.at(j)) continue;
      fit->addItem(item->m_fittingPtrVect.at(j)->m_name, j);
      if (same(draft.fit, item->m_fittingPtrVect.at(j)))
        fitRow = fit->count() - 1;
    }
    fit->setCurrentIndex(fitRow);
    table->setCellWidget(i, 2, fit);
    QObject::connect(fit, qOverload<int>(&QComboBox::currentIndexChanged),
                     &dlg, [&, i, fit](int) {
      const int index = fit->currentData().toInt();
      bindings[i].fit = index >= 0 && index < item->m_fittingPtrVect.size()
                            ? item->m_fittingPtrVect.at(index)
                            : FittingPtr();
    });

    auto *range = new QComboBox(table);
    table->setCellWidget(i, 3, range);
    rangeCombos.append(range);
    QObject::connect(range, qOverload<int>(&QComboBox::currentIndexChanged),
                     &dlg, [&, i, range](int) {
      bindings[i].rangeProfile = range->currentData().toInt();
    });

  }

  auto refreshRanges = [&] {
    const int selected = rangeList->currentRow();
    rangeList->clear();
    for (int i = 0; i < ranges.size(); ++i)
      if (ranges.at(i).active) {
        auto *entry = new QListWidgetItem(ranges.at(i).name, rangeList);
        entry->setData(Qt::UserRole, i);
      }
    if (rangeList->count())
      rangeList->setCurrentRow(qBound(0, selected, rangeList->count() - 1));
    for (int i = 0; i < rangeCombos.size(); ++i) {
      auto *combo = rangeCombos.at(i);
      const QSignalBlocker blocker(combo);
      combo->clear();
      combo->addItem(tr("未选择"), -1);
      int current = 0;
      for (int j = 0; j < ranges.size(); ++j) {
        if (!ranges.at(j).active) continue;
        combo->addItem(ranges.at(j).name, j);
        if (j == bindings.at(i).rangeProfile)
          current = combo->count() - 1;
      }
      combo->setCurrentIndex(current);
    }
  };
  auto chosenProfile = [&]() -> int {
    const auto *current = rangeList->currentItem();
    return current ? current->data(Qt::UserRole).toInt() : -1;
  };

  QObject::connect(addRange, &QPushButton::clicked, &dlg, [&] {
    int active = 0;
    for (const auto &r : ranges) if (r.active) ++active;
    if (active >= 30) {
      QMessageBox::warning(&dlg, tr("超出上限"),
                           tr("参考范围配置数量不得超过30个。"));
      return;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(
        &dlg, tr("新增参考范围配置"), tr("配置名称"), QLineEdit::Normal,
        tr("范围 %1").arg(active + 1), &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    for (const auto &other : ranges)
      if (other.active && other.name == name) {
        QMessageBox::warning(&dlg, tr("名称重复"), tr("配置名称不能重复。"));
        return;
      }
    ranges.append({RangeProfilePtr(), name,
                   {{0.0, 100.0, QString(), true}}, true});
    refreshRanges();
    for (int row = 0; row < rangeList->count(); ++row)
      if (rangeList->item(row)->data(Qt::UserRole).toInt() == ranges.size() - 1)
        rangeList->setCurrentRow(row);
  });
  QObject::connect(renameRange, &QPushButton::clicked, &dlg, [&] {
    const int index = chosenProfile();
    if (index < 0) return;
    bool ok = false;
    const QString name = QInputDialog::getText(
        &dlg, tr("重命名参考范围配置"), tr("配置名称"), QLineEdit::Normal,
        ranges[index].name, &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    for (int i = 0; i < ranges.size(); ++i)
      if (i != index && ranges[i].active && ranges[i].name == name) {
        QMessageBox::warning(&dlg, tr("名称重复"), tr("配置名称不能重复。"));
        return;
      }
    ranges[index].name = name;
    refreshRanges();
  });
  QObject::connect(editRange, &QPushButton::clicked, &dlg, [&] {
    const int index = chosenProfile();
    if (index < 0) return;
    editRanges(&dlg, ranges[index].ranges);
  });
  QObject::connect(deleteRange, &QPushButton::clicked, &dlg, [&] {
    const int index = chosenProfile();
    if (index < 0) return;
    for (const auto &draft : bindings)
      if (draft.rangeProfile == index) {
        QMessageBox::warning(&dlg, tr("配置仍被引用"),
                             tr("请先将使用该配置的组合切换到其他参考范围。"));
        return;
      }
    ranges[index].active = false;
    refreshRanges();
  });
  refreshRanges();

  auto *buttons = new QDialogButtonBox(
      QDialogButtonBox::Save | QDialogButtonBox::Cancel,
      Qt::Horizontal, &dlg);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] {
    if (!validProfiles(ranges)) {
      QMessageBox::warning(&dlg, tr("参考范围配置无效"),
                           tr("配置名称必须唯一，并且每份配置必须有且只有一个正常范围。"));
      tabs->setCurrentWidget(libraryTab);
      return;
    }
    for (const auto &binding : bindings) {
      const bool hasFit = bool(binding.fit);
      const bool hasRange = binding.rangeProfile >= 0;
      if (hasFit != hasRange ||
          (hasRange && (binding.rangeProfile >= ranges.size() ||
                        !ranges.at(binding.rangeProfile).active))) {
        QMessageBox::warning(
            &dlg, tr("绑定配置不完整"),
            tr("每个组合必须同时选择拟合曲线与参考范围，或两者都不选择。"));
        tabs->setCurrentWidget(bindingTab);
        return;
      }
    }
    dlg.accept();
  });
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
  if (dlg.exec() != QDialog::Accepted) return false;

  // Dialog accepted: update the PO object graph in one operation.
  QVector<RangeProfilePtr> resolved(ranges.size());
  for (int index = 0; index < ranges.size(); ++index) {
    const auto &draft = ranges.at(index);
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
    while (profile->m_rangePtrVect.size() > draft.ranges.size()) {
      auto range = profile->m_rangePtrVect.takeLast();
      if (range && range->m_id > 0) deletedRanges.append(range);
    }
    while (profile->m_rangePtrVect.size() < draft.ranges.size()) {
      auto range = QSharedPointer<RangePo>::create();
      range->m_id = -1;
      profile->m_rangePtrVect.append(range);
    }
    for (int i = 0; i < draft.ranges.size(); ++i) {
      auto range = profile->m_rangePtrVect.at(i);
      range->m_rangeProfilePtr = profile;
      range->m_minValue = static_cast<float>(draft.ranges.at(i).min);
      range->m_maxValue = static_cast<float>(draft.ranges.at(i).max);
      range->m_label = draft.ranges.at(i).label;
      range->m_isNormal = draft.ranges.at(i).normal;
      range->m_sortOrder = static_cast<quint32>(i);
      range->m_resultCode = static_cast<quint32>(draft.ranges.at(i).resultCode);
    }
    resolved[index] = profile;
  }

  for (const auto &draft : bindings) {
    auto binding = draft.original;
    if (!draft.fit) {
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
    binding->m_rangeProfilePtr = resolved.at(draft.rangeProfile);
  }
  return true;
}
} // namespace calibration_ui
