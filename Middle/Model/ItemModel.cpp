#include "ItemModel.h"

#include "Database/Po/FittingPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampTypePo.h"
#include "Database/Po/SubItemPo.h"

namespace {
constexpr int kColumnCount = 7;
}

ItemModel::ItemModel(QObject* parent) : QAbstractTableModel(parent) {}

int ItemModel::rowCount(const QModelIndex& parent) const {
  Q_UNUSED(parent)
  return parent.isValid() ? 0 : m_model.size();
}

int ItemModel::columnCount(const QModelIndex& parent) const {
  Q_UNUSED(parent)
  return kColumnCount;
}

QVariant ItemModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid()) return QVariant();

  const ItemPtr& po = m_model.at(realIndex(index.row()));

  if (role == Qt::DisplayRole || role == Qt::EditRole) {
    switch (index.column()) {
      case 0:
        return static_cast<int>(po->m_deviceType);
      case 1:
        return po->m_batchNumber;
      case 2:
        return po->m_expiration;
      case 3:
        return po->m_code;
      case 4:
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
  if (role != Qt::DisplayRole || ori != Qt::Horizontal) return QVariant();

  static const QString kHeaders[kColumnCount] = {
      tr("适用机型"), tr("试剂批号"), tr("过期时间"),
      tr("项目代号"), tr("项目名称"), tr("采集点数")};

  return (section >= 0 && section < kColumnCount) ? kHeaders[section]
                                                  : QVariant();
}

Qt::ItemFlags ItemModel::flags(const QModelIndex& index) const {
  if (!index.isValid()) return Qt::ItemIsEnabled;
  return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

bool ItemModel::setData(const QModelIndex& index, const QVariant& v, int role) {
  if (!index.isValid() || role != Qt::EditRole) return false;

  ItemPtr& po = m_model[realIndex(index.row())];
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
    case 2:
      changed = (po->m_expiration != v.toDate());
      po->m_expiration = v.toDate();
      break;
    case 3:
      changed = (po->m_code != v.toString());
      po->m_code = v.toString();
      break;
    case 4:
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
    emit dataChanged(index, index, {role});  // 通知视图
    qx::dao::save_with_relation_recursive(po);  // 即时持久化（可按需关闭）
  }
  return changed;
}

void ItemModel::pushBack(const ItemPtr& po) {
  const int firstRow = 0;  // 新行显示在最前
  beginInsertRows(QModelIndex(), firstRow, firstRow);
  m_model.push_back(po);
  qx::dao::save_with_relation_recursive(po);
  endInsertRows();
}

void ItemModel::removeRowPersistent(int row) {
  if (row < 0 || row >= rowCount()) return;

  beginRemoveRows(QModelIndex(), row, row);
  const int idx = realIndex(row);
  ItemPtr poPtr = m_model.at(idx);

  // 这里要先断开关系，避免循环引用导致的内存泄漏
  for (auto stPtr : poPtr->m_sampTypePtrVect) {
    stPtr->m_itemPtr.clear();
    for (auto ftPtr : stPtr->m_fittingPtrVect) {
      ftPtr->m_sampTypePtr.clear();
      ftPtr->m_subItemPtr.clear();
    }
  }
  for (auto siPtr : poPtr->m_subItemPtrVect) {
    siPtr->m_itemPtr.clear();
    for (auto rgPtr : siPtr->m_rangePtrVect) {
      rgPtr->m_subItemPtr.clear();
    }
  }
  for (auto pkPtr : poPtr->m_peakPtrVect) {
    pkPtr->m_itemPtr.clear();
  }

  qx::dao::destroy_by_id(poPtr);

  m_model.removeAt(idx);
  endRemoveRows();
}

ItemPtr ItemModel::atRow(int row) const {
  return (row < 0 || row >= rowCount()) ? ItemPtr()
                                        : m_model.at(realIndex(row));
}

void ItemModel::setRowItem(int row, ItemPtr ptr) {
  if ((row < 0 || row >= rowCount())) {
    m_model[realIndex(row)] = ptr;
  }
}

void ItemModel::fetchAll() {
  beginResetModel();
  m_model.clear();

  qx_query query;
  // query.orderDesc("id");
  qx::dao::fetch_by_query_with_all_relation(query, m_model);

  endResetModel();
}

void ItemModel::saveAll() { qx::dao::save_with_all_relation(m_model); }
