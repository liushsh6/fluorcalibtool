#include "BindingMatrixDlg.hpp"
#include "database/po/FittingPo.h"
#include "database/po/SubItemPo.h"
#include "database/po/SampTypePo.h"
#include "database/po/NormalRange.h"
#include "database/show/PoEnumMappings.h"
#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <cmath>

namespace calibration_ui {
namespace {
QString tr(const char *source) { return QCoreApplication::translate("BindingMatrixDlg", source); }
template <typename Ptr>
bool same(const Ptr &a, const Ptr &b) {
  return a && b && (a == b || (a->m_id > 0 && b->m_id > 0 && a->m_id == b->m_id));
}
struct RangeDraft {
  double low = 0.0;
  double high = 100.0;
  QString label;
  bool normal = false;
};
struct BindingDraft {
  SubItemPtr sub;
  SampTypePtr sample;
  CalibrationBindingPtr previous;
  FittingPtr profile;
  double multiplier = 1.0;
  QVector<RangeDraft> ranges;
};
bool editRanges(QWidget *owner, QVector<RangeDraft> &values) {
  QDialog dlg(owner);
  dlg.resize(630, 380);
  dlg.setWindowTitle(tr("独立参考范围"));
  auto *layout = new QVBoxLayout(&dlg);
  auto *grid = new QTableWidget(&dlg);
  grid->setColumnCount(4);
  grid->setHorizontalHeaderLabels({tr("最小值"), tr("最大值"), tr("标签"), tr("正常范围")});
  grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  auto *group = new QButtonGroup(&dlg);
  group->setExclusive(true);
  auto add = [&](const RangeDraft &value) {
    const int row = grid->rowCount();
    grid->insertRow(row);
    grid->setItem(row, 0, new QTableWidgetItem(QString::number(value.low, 'g', 12)));
    grid->setItem(row, 1, new QTableWidgetItem(QString::number(value.high, 'g', 12)));
    grid->setItem(row, 2, new QTableWidgetItem(value.label));
    auto *normal = new QRadioButton(grid);
    group->addButton(normal);
    normal->setChecked(value.normal);
    grid->setCellWidget(row, 3, normal);
  };
  if (values.isEmpty()) values.append({0, 100, QString(), true});
  for (const auto &value : values) add(value);
  layout->addWidget(grid);
  auto *row = new QHBoxLayout;
  auto *addBtn = new QPushButton(tr("添加范围"), &dlg);
  auto *removeBtn = new QPushButton(tr("删除选中范围"), &dlg);
  row->addWidget(addBtn);
  row->addWidget(removeBtn);
  layout->addLayout(row);
  QObject::connect(addBtn, &QPushButton::clicked, &dlg, [&] {
    if (grid->rowCount() < 6) add({0, 100, QString(), false});
  });
  QObject::connect(removeBtn, &QPushButton::clicked, &dlg, [&] {
    const int index = grid->currentRow();
    if (index < 0 || grid->rowCount() <= 1) return;
    auto *button = qobject_cast<QRadioButton *>(grid->cellWidget(index, 3));
    if (button) group->removeButton(button);
    grid->removeRow(index);
    if (!group->checkedButton() && grid->rowCount())
      qobject_cast<QRadioButton *>(grid->cellWidget(0, 3))->setChecked(true);
  });
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel,
                                       Qt::Horizontal, &dlg);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
  while (dlg.exec() == QDialog::Accepted) {
    QVector<RangeDraft> next;
    bool valid = true;
    int normalCount = 0;
    for (int i = 0; i < grid->rowCount(); ++i) {
      bool lowOk = false, highOk = false;
      const double low = grid->item(i, 0)->text().toDouble(&lowOk);
      const double high = grid->item(i, 1)->text().toDouble(&highOk);
      const bool normal =
          qobject_cast<QRadioButton *>(grid->cellWidget(i, 3))->isChecked();
      valid &= lowOk && highOk && std::isfinite(low) && std::isfinite(high) && low < high;
      normalCount += normal ? 1 : 0;
      next.append({low, high, grid->item(i, 2)->text(), normal});
    }
    if (valid && normalCount == 1) {
      values = next;
      return true;
    }
    QMessageBox::warning(&dlg, tr("无效参考范围"),
        tr("每个范围的最小值必须小于最大值，且只能选择一个正常范围。"));
  }
  return false;
}
} // namespace

bool editBindings(const ItemPtr &item,
                  CalibrationBindingPtrVect &deletedBindings,
                  RangePtrVect &deletedRanges, QWidget *parent) {
  if (!item) return false;
  const auto &profiles = item->m_fittingPtrVect;
  QVector<BindingDraft> drafts;
  drafts.reserve(item->m_subItemPtrVect.size() * item->m_sampTypePtrVect.size());
  for (const auto &sub : item->m_subItemPtrVect) {
    for (const auto &sample : item->m_sampTypePtrVect) {
      BindingDraft draft;
      draft.sub = sub;
      draft.sample = sample;
      for (const auto &binding : item->m_bindingPtrVect)
        if (binding && same(binding->m_subItemPtr, sub) &&
            same(binding->m_sampTypePtr, sample)) {
          draft.previous = binding;
          draft.profile = binding->m_fittingPtr;
          draft.multiplier = binding->m_dilutionFactor;
          break;
        }
      const auto &ranges = draft.previous ? draft.previous->m_rangePtrVect
                                          : sub->m_rangePtrVect;
      for (const auto &range : ranges)
        if (range) draft.ranges.append({range->m_minValue, range->m_maxValue,
                                       range->m_label, range->m_isNormal});
      if (draft.ranges.isEmpty())
        draft.ranges.append({0, 100, QString(), true});
      drafts.append(draft);
    }
  }

  QDialog dlg(parent);
  dlg.setWindowTitle(tr("项目 × 样本类型：拟合绑定"));
  dlg.resize(960, 560);
  auto *layout = new QVBoxLayout(&dlg);
  auto *table = new QTableWidget(drafts.size(), 5, &dlg);
  table->setHorizontalHeaderLabels({tr("检测项目"), tr("样本类型"),
                                    tr("拟合曲线"), tr("浓度倍率"), tr("参考范围")});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->verticalHeader()->setDefaultSectionSize(36);
  for (int i = 0; i < drafts.size(); ++i) {
    auto &draft = drafts[i];
    auto *subCell = new QTableWidgetItem(draft.sub->m_name);
    subCell->setFlags(Qt::ItemIsEnabled);
    table->setItem(i, 0, subCell);
    auto *sampleCell = new QTableWidgetItem(EnumMappings::toText(draft.sample->m_sampType));
    sampleCell->setFlags(Qt::ItemIsEnabled);
    table->setItem(i, 1, sampleCell);
    auto *chooser = new QComboBox(table);
    chooser->addItem(tr("未绑定"), -1);
    int selection = 0;
    for (int j = 0; j < profiles.size(); ++j) {
      if (!profiles[j]) continue;
      chooser->addItem(profiles[j]->m_name, j);
      if (same(profiles[j], draft.profile)) selection = chooser->count() - 1;
    }
    chooser->setCurrentIndex(selection);
    table->setCellWidget(i, 2, chooser);
    QObject::connect(chooser, qOverload<int>(&QComboBox::currentIndexChanged),
                     &dlg, [&,i,chooser](int) {
      const int index = chooser->currentData().toInt();
      drafts[i].profile = index >= 0 && index < profiles.size() ? profiles.at(index)
                                                               : FittingPtr();
    });
    auto *factor = new QDoubleSpinBox(table);
    factor->setRange(0.000001, 1000000.0);
    factor->setDecimals(6);
    factor->setValue(draft.multiplier > 0 ? draft.multiplier : 1.0);
    table->setCellWidget(i, 3, factor);
    QObject::connect(factor, qOverload<double>(&QDoubleSpinBox::valueChanged),
                     &dlg, [&,i](double value) { drafts[i].multiplier = value; });
    auto *edit = new QPushButton(tr("编辑范围"), table);
    table->setCellWidget(i, 4, edit);
    QObject::connect(edit, &QPushButton::clicked, &dlg,
                     [&,i] { editRanges(&dlg, drafts[i].ranges); });
  }
  layout->addWidget(table);
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel,
                                       Qt::Horizontal, &dlg);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
  if (dlg.exec() != QDialog::Accepted) return false;

  for (const auto &draft : drafts) {
    auto binding = draft.previous;
    if (!draft.profile) {
      if (binding) {
        item->m_bindingPtrVect.removeOne(binding);
        deletedBindings.append(binding);
      }
      continue;
    }
    if (!binding) {
      binding = QSharedPointer<CalibrationBindingPo>::create();
      binding->m_id = -1;
      item->m_bindingPtrVect.append(binding);
    }
    binding->m_itemPtr = item;
    binding->m_subItemPtr = draft.sub;
    binding->m_sampTypePtr = draft.sample;
    binding->m_fittingPtr = draft.profile;
    binding->m_dilutionFactor = draft.multiplier;
    while (binding->m_rangePtrVect.size() > draft.ranges.size()) {
      auto range = binding->m_rangePtrVect.takeLast();
      if (range && range->m_id > 0) deletedRanges.append(range);
    }
    while (binding->m_rangePtrVect.size() < draft.ranges.size()) {
      auto range = QSharedPointer<RangePo>::create();
      range->m_id = -1;
      binding->m_rangePtrVect.append(range);
    }
    for (int i = 0; i < draft.ranges.size(); ++i) {
      auto range = binding->m_rangePtrVect[i];
      const auto &draftRange = draft.ranges[i];
      range->m_bindingPtr = binding;
      range->m_subItemPtr.clear();
      range->m_minValue = static_cast<float>(draftRange.low);
      range->m_maxValue = static_cast<float>(draftRange.high);
      range->m_label = draftRange.label;
      range->m_isNormal = draftRange.normal;
    }
  }
  return true;
}
} // namespace calibration_ui
