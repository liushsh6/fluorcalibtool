#include "MeasurementTableModel.h"

#include <algorithm>
#include <memory>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QScrollBar>
#include <QTableView>

MeasurementTableModel::MeasurementTableModel(QObject *parent)
    : QAbstractTableModel(parent) {}

int MeasurementTableModel::rowCount(const QModelIndex &parent) const {
  return parent.isValid() ? 0 : m_rows.size();
}
int MeasurementTableModel::columnCount(const QModelIndex &parent) const {
  return parent.isValid() ? 0 : m_rawColumns + m_resultHeaders.size();
}
QVariant MeasurementTableModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() >= m_rows.size() ||
      index.column() >= columnCount())
    return {};
  const auto &row = m_rows[index.row()];
  if (role == Qt::UserRole)
    return row.recordId;
  if (role == Qt::UserRole + 1)
    return row.key;
  const int result = index.column() - m_rawColumns;
  if (role == Qt::ToolTipRole)
    return result >= 0 ? row.tooltips.value(result) : QVariant{};
  if (role != Qt::DisplayRole && role != Qt::EditRole)
    return {};
  return result >= 0 ? row.results.value(result)
                     : row.raw.value(index.column());
}
QVariant MeasurementTableModel::headerData(int section,
                                           Qt::Orientation orientation,
                                           int role) const {
  if (role != Qt::DisplayRole)
    return {};
  if (orientation == Qt::Vertical)
    return section + 1;
  return section < m_rawColumns ? QString::number(section)
                                : m_resultHeaders.value(section - m_rawColumns);
}
bool MeasurementTableModel::removeRows(int row, int count,
                                       const QModelIndex &parent) {
  if (parent.isValid() || row < 0 || count <= 0 || row + count > m_rows.size())
    return false;
  beginRemoveRows({}, row, row + count - 1);
  m_rows.remove(row, count);
  endRemoveRows();
  return true;
}
QVariant MeasurementTableModel::resultValue(int row, int column) const {
  return row >= 0 && row < m_rows.size() ? m_rows[row].results.value(column)
                                         : QVariant{};
}
qint64 MeasurementTableModel::recordId(int row) const {
  return row >= 0 && row < m_rows.size() ? m_rows[row].recordId : 0;
}
qint64 MeasurementTableModel::rowKey(int row) const {
  return row >= 0 && row < m_rows.size() ? m_rows[row].key : 0;
}
int MeasurementTableModel::rowForKey(qint64 key) const {
  for (int i = 0; i < m_rows.size(); ++i)
    if (m_rows[i].key == key)
      return i;
  return -1;
}
void MeasurementTableModel::setRawColumnCount(int count) {
  count = std::max(1, count);
  if (count == m_rawColumns)
    return;
  emit schemaAboutToChange();
  if (count > m_rawColumns) {
    beginInsertColumns({}, m_rawColumns, count - 1);
    m_rawColumns = count;
    endInsertColumns();
  } else {
    beginRemoveColumns({}, count, m_rawColumns - 1);
    m_rawColumns = count;
    endRemoveColumns();
  }
  emit schemaChanged();
}
void MeasurementTableModel::setResultHeaders(const QStringList &headers) {
  const int oldCount = m_resultHeaders.size();
  if (headers.size() != oldCount)
    emit schemaAboutToChange();
  if (headers.size() > oldCount) {
    beginInsertColumns({}, m_rawColumns + oldCount,
                       m_rawColumns + headers.size() - 1);
    m_resultHeaders = headers;
    endInsertColumns();
  } else if (headers.size() < oldCount) {
    beginRemoveColumns({}, m_rawColumns + headers.size(),
                       m_rawColumns + oldCount - 1);
    m_resultHeaders = headers;
    endRemoveColumns();
  } else {
    m_resultHeaders = headers;
  }
  if (!headers.isEmpty())
    emit headerDataChanged(Qt::Horizontal, m_rawColumns, columnCount() - 1);
  if (headers.size() != oldCount)
    emit schemaChanged();
}
void MeasurementTableModel::appendRow(Row row) {
  if (!row.key)
    row.key = m_nextKey++;
  else
    m_nextKey = std::max(m_nextKey, row.key + 1);
  setRawColumnCount(std::max(m_rawColumns, row.raw.size()));
  const int position = m_rows.size();
  beginInsertRows({}, position, position);
  m_rows.append(std::move(row));
  endInsertRows();
}
void MeasurementTableModel::replaceResults(int row, QVector<QVariant> results,
                                           QStringList tooltips) {
  if (row < 0 || row >= m_rows.size())
    return;
  m_rows[row].results = std::move(results);
  m_rows[row].tooltips = std::move(tooltips);
  if (!m_resultHeaders.isEmpty())
    emit dataChanged(index(row, m_rawColumns), index(row, columnCount() - 1));
}
void MeasurementTableModel::remapRecordIds(const QHash<qint64, qint64> &ids) {
  for (int row = 0; row < m_rows.size(); ++row) {
    auto assigned = ids.constFind(m_rows[row].recordId);
    if (assigned == ids.cend())
      continue;
    m_rows[row].recordId = assigned.value();
    emit dataChanged(index(row, 0), index(row, columnCount() - 1),
                     {Qt::UserRole});
  }
}
void MeasurementTableModel::clear() {
  if (!m_rows.isEmpty())
    removeRows(0, m_rows.size());
}

void bindMeasurementTables(QTableView *rawView, QTableView *resultView,
                           MeasurementTableModel *model) {
  rawView->setModel(model);
  resultView->setModel(model);
  auto *unusedSelection = resultView->selectionModel();
  resultView->setSelectionModel(rawView->selectionModel());
  delete unusedSelection;
  for (auto *view : {rawView, resultView}) {
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    view->horizontalHeader()->setFixedHeight(
        rawView->horizontalHeader()->sizeHint().height());
    view->verticalHeader()->setDefaultSectionSize(
        rawView->verticalHeader()->defaultSectionSize());
  }
  rawView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  resultView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
  resultView->verticalHeader()->hide();
  auto columns = [rawView, resultView, model] {
    for (int column = 0; column < model->columnCount(); ++column) {
      rawView->setColumnHidden(column, column >= model->rawColumnCount());
      resultView->setColumnHidden(column, column < model->rawColumnCount());
    }
  };
  QObject::connect(model, &QAbstractItemModel::columnsInserted, rawView,
                   columns);
  QObject::connect(model, &QAbstractItemModel::columnsRemoved, rawView,
                   columns);
  columns();
  struct SelectionSnapshot {
    QVector<qint64> keys;
    qint64 currentKey = 0;
    int column = -1;
    bool result = false;
  };
  auto snapshot = std::make_shared<SelectionSnapshot>();
  auto *selection = rawView->selectionModel();
  QObject::connect(
      model, &MeasurementTableModel::schemaAboutToChange, rawView,
      [selection, model, snapshot] {
        snapshot->keys.clear();
        for (const auto &row : selection->selectedRows())
          snapshot->keys.append(model->rowKey(row.row()));
        const auto current = selection->currentIndex();
        snapshot->currentKey =
            current.isValid() ? model->rowKey(current.row()) : 0;
        snapshot->result = current.column() >= model->rawColumnCount();
        snapshot->column =
            current.column() - (snapshot->result ? model->rawColumnCount() : 0);
      });
  QObject::connect(
      model, &MeasurementTableModel::schemaChanged, rawView,
      [selection, model, snapshot] {
        QItemSelection rows;
        for (qint64 key : snapshot->keys) {
          const int row = model->rowForKey(key);
          if (row >= 0)
            rows.select(model->index(row, 0),
                        model->index(row, model->columnCount() - 1));
        }
        selection->select(rows, QItemSelectionModel::ClearAndSelect |
                                    QItemSelectionModel::Rows);
        const int row = model->rowForKey(snapshot->currentKey);
        const int count = snapshot->result ? model->resultColumnCount()
                                           : model->rawColumnCount();
        const int column = std::min(snapshot->column, count - 1);
        selection->setCurrentIndex(
            row >= 0 && column >= 0
                ? model->index(
                      row,
                      column + (snapshot->result ? model->rawColumnCount() : 0))
                : QModelIndex{},
            QItemSelectionModel::NoUpdate);
      });
  for (auto pair :
       {qMakePair(rawView, resultView), qMakePair(resultView, rawView)}) {
    QObject::connect(pair.first->verticalScrollBar(), &QScrollBar::valueChanged,
                     pair.second, [view = pair.second](int value) {
                       if (view->verticalScrollBar()->value() != value)
                         view->verticalScrollBar()->setValue(value);
                     });
    QObject::connect(pair.first->verticalHeader(), &QHeaderView::sectionResized,
                     pair.second, [view = pair.second](int row, int, int size) {
                       if (view->rowHeight(row) != size)
                         view->setRowHeight(row, size);
                     });
  }
}
