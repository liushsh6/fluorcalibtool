#include "IGroupModel.h"

#include "Database/Po/ItemPo.h"
#include "MacrosLog.h"

IGroupModel::IGroupModel(QObject *parent) : QAbstractTableModel{parent} {}

int IGroupModel::rowCount(const QModelIndex &parent) const {
  Q_UNUSED(parent);
  return m_model.size();
}

int IGroupModel::columnCount(const QModelIndex &parent) const {
  Q_UNUSED(parent)
  return 8;
}

QVariant IGroupModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid()) return QVariant();
  if ((role == Qt::DisplayRole) || (role == Qt::EditRole)) {
    auto po = m_model.at(m_model.size() - 1 - index.row());
    switch (index.column()) {
      case 0: {
        return (int)po->m_deviceType;
      } break;
      case 1: {
        return po->m_batchNumber;
      } break;
      case 2: {
        return po->m_serialNumber;
      } break;
      case 3: {
        return po->m_expiration;
      } break;
      case 4: {
        return po->m_code;
      } break;
      case 5: {
        return po->m_name;
      } break;
      case 6: {
        return po->m_collectingPoints;
      } break;
    }
  }

  return QVariant();
}

QVariant IGroupModel::headerData(int section, Qt::Orientation orientation,
                                 int role) const {
  if (role == Qt::DisplayRole && orientation == Qt::Horizontal) {
    switch (section) {
      case 0:
        return tr("适用机型");
      case 1:
        return tr("试剂批号");
      case 2:
        return tr("试剂序号");
      case 3:
        return tr("过期时间");
      case 4:
        return tr("项目代号");
      case 5:
        return tr("项目名称");
      case 6:
        return tr("采集点数");
      default:
        return QVariant();
    }
  }
  return QVariant();
}

Qt::ItemFlags IGroupModel::flags(const QModelIndex &index) const {
  if (!index.isValid()) {
    return Qt::ItemIsEnabled;
  }
  return (Qt::ItemIsEditable | QAbstractItemModel::flags(index));
}

bool IGroupModel::setData(const QModelIndex &index, const QVariant &value,
                          int role) {
  if (index.isValid() && role == Qt::EditRole) {
    auto po = m_model.at(m_model.size() - 1 - index.row());
    switch (index.column()) {
      case 0: {
        po->m_deviceType = static_cast<DeviceType>(value.toInt());
      } break;
      case 1: {
        po->m_batchNumber = value.toString();
      } break;
      case 2: {
        po->m_serialNumber = value.toInt();
      } break;
      case 3: {
        po->m_expiration = value.toDate();
      } break;
      case 4: {
        po->m_code = value.toString();
      } break;
      case 5: {
        po->m_name = value.toString();
      } break;
      case 6: {
        po->m_collectingPoints = value.toUInt();
      } break;
    }
    emit dataChanged(index, index, {role});
    return true;
  }
  return false;
}

void IGroupModel::pushBack(ItemGroupPtr poPtr) {
  this->beginInsertRows(QModelIndex(), 0, 0);

  LOG_INFO << poPtr->m_peakValuePtrVect.size();
  LOG_INFO << poPtr->m_itemPtrVect.size();
  for (auto ptr : poPtr->m_itemPtrVect) {
    LOG_INFO << ptr->m_rangePtrVect.size();
  }

  // 刷入数据库
  qx::dao::save_with_relation_recursive(poPtr);

  // 内存中插入一条数据
  m_model.push_back(poPtr);

  this->endInsertRows();
}

void IGroupModel::remove(int row) {
  this->beginRemoveRows(QModelIndex(), 0, 0);

  auto index = m_model.size() - 1 - row;

  // 刷新数据库
  // qx::dao::delete_by_id(m_model.at(index));

  qx::dao::destroy_by_id(m_model.at(index));

  // 内存中删除一条数据
  m_model.erase(m_model.begin() + index);

  this->endRemoveRows();
}

ItemGroupPtr IGroupModel::atRow(int row) {
  return m_model.at(m_model.size() - 1 - row);
}

void IGroupModel::fetchAll() {
  this->beginResetModel();
  // 查出全部数据
  qx_query query;
  // query.orderDesc("id");
  qx::dao::fetch_by_query_with_all_relation(query, m_model);

  // QStringList relMain;
  // relMain << "list_item.list_samp.list_calib_data"
  //         << "list_samp_type.list_samp.list_calib_data";
  // qx::dao::fetch_all_with_relation(relMain, m_model);

  this->endResetModel();
}

void IGroupModel::save() {
  // 保存全部数据
  qx::dao::save_with_all_relation(m_model);
}
