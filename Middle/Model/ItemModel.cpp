#include "ItemModel.h"

#include "Database/Po/FittingPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/PoCleanup.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampTypePo.h"
#include "Database/Po/SubItemPo.h"

// 额外
#include "Database/Po/PoCleanup.h"

ItemModel::ItemModel(QObject *parent) : QAbstractTableModel(parent) {}

int ItemModel::rowCount(const QModelIndex &parent) const {
  Q_UNUSED(parent)
  return parent.isValid() ? 0 : m_model.size();
}

int ItemModel::columnCount(const QModelIndex &parent) const {
  Q_UNUSED(parent)
  return kColumnCount;
}

QVariant ItemModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid())
    return QVariant();

  const ItemPtr &po = m_model.at(realIndex(index.row()));

  if (role == Qt::DisplayRole || role == Qt::EditRole) {
    switch (index.column()) {
    case 0:
      return static_cast<int>(po->m_deviceType);
    case 1:
      return po->m_batchNumber;
    case 4:
      return po->m_expiration.toString("yyyy-MM-dd");
    case 3:
      return po->m_code;
    case 2:
      return po->m_name;
    case 5:
      return po->m_collectingPoints;
    default:
      return QVariant();
    }
  }
  return QVariant();
}

QVariant ItemModel::headerData(int section, Qt::Orientation ori,
                               int role) const {
  if (role != Qt::DisplayRole || ori != Qt::Horizontal)
    return QVariant();

  static const QString kHeaders[kColumnCount] = {
      tr("适用机型"), tr("试剂批号"), tr("项目名称"),
      tr("项目代号"), tr("过期时间"), tr("采集点数")};

  return (section >= 0 && section < kColumnCount) ? kHeaders[section]
                                                  : QVariant();
}

Qt::ItemFlags ItemModel::flags(const QModelIndex &index) const {
  if (!index.isValid())
    return Qt::ItemIsEnabled;
  return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

bool ItemModel::setData(const QModelIndex &index, const QVariant &v, int role) {
  if (!index.isValid() || role != Qt::EditRole)
    return false;

  ItemPtr &po = m_model[realIndex(index.row())];
  bool changed = false;

  switch (index.column()) {
  case 0:
    changed = (po->m_deviceType != static_cast<DeviceType>(v.toInt()));
    po->m_deviceType = static_cast<DeviceType>(v.toInt());
    break;
  case 1:
    changed = (po->m_batchNumber != v.toString());
    po->m_batchNumber = v.toString();
    break;
  case 4:
    changed = (po->m_expiration != v.toDate());
    po->m_expiration = v.toDate();
    break;
  case 3:
    changed = (po->m_code != v.toString());
    po->m_code = v.toString();
    break;
  case 2:
    changed = (po->m_name != v.toString());
    po->m_name = v.toString();
    break;
  case 5:
    changed = (po->m_collectingPoints != v.toUInt());
    po->m_collectingPoints = v.toUInt();
    break;
  default:
    return false;
  }

  if (changed) {
    emit dataChanged(index, index, {role}); // 通知视图
    qx::dao::save_with_relation_recursive(po); // 即时持久化（可按需关闭）
  }
  return changed;
}

void ItemModel::pushBack(const ItemPtr &item, QVector<FittingPtr> fittings) {
  if (item.isNull() && fittings.isEmpty())
    return;

  qx::QxSession session;
  session += qx::dao::save_with_relation_recursive(item);
  session += qx::dao::save_with_relation_recursive(fittings);
  if (!session.isValid()) {
    session.commit();
  }

  if (session.isValid()) {
    session.commit();
  } else {
    session.rollback();
    LOG_DEBUG << session.lastError().text();
    return;
  }

  ++m_totalRows;

  if (m_currentPage == 0) {
    refresh(); // 重新按“时间DESC”拉第一页 → 新数据自然在最上面
  }
}

void ItemModel::removeRowPersistent(int row) {
  if (row < 0 || row >= rowCount())
    return;

  qx::QxSession session;

  const int idxStorage = realIndex(row);
  ItemPtr poPtr = m_model.at(idxStorage);

  session += qx::dao::destroy_by_id(poPtr);
  PoCleanup::detachAndFree(poPtr);

  beginRemoveRows(QModelIndex(), row, row);
  m_model.removeAt(row);
  endRemoveRows();

  if (m_totalRows > 0)
    --m_totalRows;

  const int want = m_pageSize - m_model.size();
  if (want > 0) {
    const int pageStart = m_currentPage * m_pageSize; // ← 0 基

    // 从“当前页已显示的条数”之后继续拉（按同一排序）
    const int offset = pageStart + m_model.size();

    qx_query qIds = m_queryCdi;
    qIds.limit(want, offset);

    QVector<ItemPtr> extraVect;
    session += qx::dao::fetch_by_query(qIds, extraVect, nullptr, {"id"});

    if (extraVect.size() > 0) {
      auto extra = extraVect.first();
      session += qx::dao::fetch_by_id_with_all_relation(extra);

      const int oldSz = m_model.size();
      beginInsertRows(QModelIndex(), oldSz, oldSz + 1);
      m_model.push_back(extra); // 末尾补齐
      endInsertRows();
    } else {
      // 拉不到，说明已经到全局末尾：如果当页变空且不是第一页，回退一页并整体重载
      if (m_model.isEmpty() && m_currentPage > 0) {
        m_currentPage = pageCount() - 1; // 0 基
        // m_currentPage = std::max(1, pageCount()); // 1 基：回退到最后一页
        loadPage(m_currentPage); // 整页重载（内部应 reset）
      }
    }
  }

  emit pageChanged(m_currentPage, pageCount(), m_totalRows);

#if 0

  if (row < 0 || row >= rowCount()) return;

  const int idx = realIndex(row);
  ItemPtr poPtr = m_model.at(idx);

  qx::dao::destroy_by_id(poPtr);
  PoCleanup::detachAndFree(poPtr);

  beginRemoveRows(QModelIndex(), row, row);
  m_model.removeAt(idx);
  endRemoveRows();

  if (m_totalRows > 0) --m_totalRows;

  const int want = m_pageSize - m_model.size();
  if (want > 0) {
    // 只设一次 limit：从“当前页起点 + 当前页现有条数”处继续拉
    const int offset = m_currentPage * m_pageSize + m_model.size();

    qx_query q = m_queryCdi;  // 基础查询（含 where / order），不带 limit
    q.limit(want, offset);  // 只调用一次 limit(max, skip)

    QVector<ItemPtr> extra;
    qx::dao::fetch_by_query_with_all_relation(q, extra);
    if (!extra.isEmpty()) {
      const int oldSz = m_model.size();
      beginInsertRows(QModelIndex(), oldSz, oldSz + extra.size() - 1);
      for (auto& e : extra) m_model.push_back(e);
      endInsertRows();
    } else {
      if (m_currentPage >= pageCount() && m_currentPage > 0) {
        m_currentPage = pageCount() - 1;
        loadPage(m_currentPage);
        // emit pageChanged(m_currentPage, pageCount(), m_totalRows);
      }
    }
  }

  emit pageChanged(m_currentPage, pageCount(), m_totalRows);
#endif
}

ItemPtr ItemModel::atRow(int row) const {
  return (row < 0 || row >= rowCount()) ? ItemPtr()
                                        : m_model.at(realIndex(row));
}

void ItemModel::setRowItem(int row, ItemPtr ptr) {
  if (row < 0 || row >= rowCount())
    return;
  m_model[realIndex(row)] = ptr;
  emit dataChanged(index(row, 0), index(row, columnCount() - 1));
}

void ItemModel::clearModel() {
  for (auto ptr : m_model)
    PoCleanup::detachAndFree(ptr);
  m_model.clear();
}

void ItemModel::saveAll() { qx::dao::save_with_all_relation(m_model); }

void ItemModel::setQuery(const qx_query &q) {
  m_queryCdi = q;

  m_queryCdi.orderDesc("t_item.id");

  // fetchFirstPage();
}

void ItemModel::setPageSize(int sz) {
  if (sz <= 0)
    sz = 1;
  if (m_pageSize == sz)
    return;
  m_pageSize = sz;
  // 页大小变动，回第一页以避免越界
  // fetchFirstPage();
}

void ItemModel::goToPage(int pageIndex) {
  const int pc = pageCount();
  if (pc == 0) { // 无数据
    beginResetModel();

    this->clearModel();

    endResetModel();
    m_currentPage = 0;
    emit pageChanged(1, 1, m_totalRows);
    return;
  }
  if (pageIndex < 0)
    pageIndex = 0;
  if (pageIndex >= pc)
    pageIndex = pc - 1;
  if (pageIndex == m_currentPage)
    return;
  loadPage(pageIndex);

  emit pageChanged(m_currentPage, pc, m_totalRows);
}

void ItemModel::nextPage() { goToPage(m_currentPage + 1); }
void ItemModel::prevPage() { goToPage(m_currentPage - 1); }
void ItemModel::firstPage() { goToPage(0); }
void ItemModel::lastPage() { goToPage(pageCount()); }

void ItemModel::refresh() {
  const int pc = pageCount();
  // 重新统计总数并拉取当前页（防止越界）
  recalcTotalRows();
  if (pc == 0) {
    beginResetModel();
    this->clearModel();
    endResetModel();
    m_currentPage = 0;
    emit pageChanged(1, 1, 0);
    return;
  }
  if (m_currentPage >= pc)
    m_currentPage = pc - 1;
  loadPage(m_currentPage);
  emit pageChanged(m_currentPage, pc == 0 ? 1 : pc, m_totalRows);
}

void ItemModel::fetchFirstPage() {
  const int pc = pageCount();
  recalcTotalRows();
  m_currentPage = 0;
  loadPage(m_currentPage);
  emit pageChanged(m_currentPage, pc == 0 ? 1 : pc, m_totalRows);
}

void ItemModel::recalcTotalRows() {
  m_totalRows = qx::dao::count<ItemPo>(m_queryCdi);
}

void ItemModel::loadPage(int pageIdx) {
  beginResetModel();
  this->clearModel();

  qx::QxSession session;

  qx_query qIds = m_queryCdi;
  qIds.limit(m_pageSize, pageIdx * m_pageSize);

  session += qx::dao::fetch_by_query(qIds, m_model, nullptr, {"id"});

  if (m_model.isEmpty()) {
    endResetModel();
    m_currentPage = pageIdx;
    return;
  }

  session += qx::dao::fetch_by_id_with_all_relation(/*qPage, */ m_model);

  endResetModel();
  m_currentPage = pageIdx;
}
