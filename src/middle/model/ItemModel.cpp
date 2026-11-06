#include "ItemModel.h"
#include <algorithm>

ItemModel::ItemModel(QObject *parent)
    : ItemModel(ItemRepository::instance(), parent) {}
ItemModel::ItemModel(ItemRepository &repository, QObject *parent)
    : QAbstractTableModel(parent), m_repository(&repository) {}
int ItemModel::rowCount(const QModelIndex &parent) const {
  return parent.isValid() ? 0 : m_summaries.size();
}
int ItemModel::columnCount(const QModelIndex &parent) const {
  return parent.isValid() ? 0 : 6;
}
QVariant ItemModel::data(const QModelIndex &index, int role) const {
  const auto *item = summaryAt(index.row());
  if (!index.isValid() || !item ||
      (role != Qt::DisplayRole && role != Qt::EditRole))
    return {};
  switch (index.column()) {
  case 0:
    return int(item->deviceType);
  case 1:
    return item->batchNumber;
  case 2:
    return item->name;
  case 3:
    return item->code;
  case 4:
    return item->expiration.toString("yyyy-MM-dd");
  case 5:
    return item->collectingPoints;
  default:
    return {};
  }
}
QVariant ItemModel::headerData(int section, Qt::Orientation orientation,
                               int role) const {
  if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
    return {};
  const QString headers[] = {tr("适用机型"), tr("试剂批号"), tr("项目名称"),
                             tr("项目代号"), tr("过期时间"), tr("采集点数")};
  return section >= 0 && section < 6 ? QVariant(headers[section]) : QVariant();
}
Qt::ItemFlags ItemModel::flags(const QModelIndex &index) const {
  return index.isValid() ? Qt::ItemIsEnabled | Qt::ItemIsSelectable
                         : Qt::NoItemFlags;
}
const ItemSummary *ItemModel::summaryAt(int row) const {
  return row >= 0 && row < m_summaries.size() ? &m_summaries[row] : nullptr;
}
bool ItemModel::removeSummary(int row, QString *error) {
  const auto *summary = summaryAt(row);
  if (!summary) {
    if (error)
      *error = tr("未选择项目");
    return false;
  }
  if (!m_repository->remove(summary->id, error))
    return false;
  refresh();
  return true;
}
void ItemModel::setPageSize(int size) {
  m_pageSize = std::max(1, size);
  m_currentPage = 0;
}
bool ItemModel::loadPage(int page) {
  QString error;
  const auto total = m_repository->count(&error);
  if (!error.isEmpty()) {
    emit queryFailed(error);
    return false;
  }
  const int pages = int((total + m_pageSize - 1) / m_pageSize);
  page = qBound(0, page, std::max(0, pages - 1));
  auto summaries =
      m_repository->summaries(page * m_pageSize, m_pageSize, &error);
  if (!error.isEmpty()) {
    emit queryFailed(error);
    return false;
  }
  beginResetModel();
  m_summaries = std::move(summaries);
  m_currentPage = page;
  m_totalRows = total;
  endResetModel();
  emit pageChanged(m_currentPage, pageCount(), m_totalRows);
  return true;
}
void ItemModel::goToPage(int page) { loadPage(page); }
void ItemModel::nextPage() { goToPage(m_currentPage + 1); }
void ItemModel::prevPage() { goToPage(m_currentPage - 1); }
void ItemModel::firstPage() { goToPage(0); }
void ItemModel::lastPage() { goToPage(std::max(0, pageCount() - 1)); }
void ItemModel::refresh() { loadPage(m_currentPage); }
void ItemModel::fetchFirstPage() { loadPage(0); }
