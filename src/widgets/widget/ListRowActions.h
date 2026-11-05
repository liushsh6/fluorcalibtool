#pragma once

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QItemSelectionModel>
#include <QItemSelection>
#include <QSignalBlocker>
#include <QVector>
#include <algorithm>

namespace ListRowActions {

// Only an explicitly selected row can be deleted; currentIndex() alone is
// insufficient (it can remain set after the selection was cleared).
inline int selectedRow(const QAbstractItemView *view) {
  if (!view || !view->selectionModel())
    return -1;
  const auto rows = view->selectionModel()->selectedRows();
  return rows.isEmpty() ? -1 : rows.first().row();
}

// Stable deletion order for multi-select data tables (bottom to top).
inline QVector<int> selectedRowsDescending(const QAbstractItemView *view) {
  QVector<int> rows;
  if (!view || !view->selectionModel())
    return rows;
  for (const auto &index : view->selectionModel()->selectedRows())
    rows.append(index.row());
  std::sort(rows.begin(), rows.end(), std::greater<int>());
  rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
  return rows;
}

// Keep paired data/result tables in sync using the destination model's
// indices; indices from the source model must never be passed to another model.
inline void mirrorRowSelection(const QItemSelection &selected,
                               const QItemSelection &deselected,
                               QItemSelectionModel *target) {
  if (!target || !target->model()) return;
  const QSignalBlocker blocker(target);
  auto apply = [target](const QItemSelection &changes,
                        QItemSelectionModel::SelectionFlag action) {
    for (const auto &range : changes)
      for (int row = range.top(); row <= range.bottom(); ++row) {
        const auto index = target->model()->index(row, 0);
        if (index.isValid())
          target->select(index, action | QItemSelectionModel::Rows);
      }
  };
  apply(deselected, QItemSelectionModel::Deselect);
  apply(selected, QItemSelectionModel::Select);
}

// After insert/delete, move the selection to a visible existing row.
inline void selectRow(QAbstractItemView *view, int row) {
  if (!view || !view->model() || !view->selectionModel())
    return;
  auto *selection = view->selectionModel();
  if (row < 0 || row >= view->model()->rowCount()) {
    selection->clearSelection();
    selection->setCurrentIndex(QModelIndex(), QItemSelectionModel::NoUpdate);
    return;
  }
  const QModelIndex index = view->model()->index(row, 0);
  selection->setCurrentIndex(
      index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
  view->scrollTo(index);
}

} // namespace ListRowActions
