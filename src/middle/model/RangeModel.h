#ifndef RANGEMODEL_H
#define RANGEMODEL_H

#include <QAbstractTableModel>

#include "database/po/RangePo.h"

class RangeTableModel : public QAbstractTableModel {
  Q_OBJECT
 public:
  explicit RangeTableModel(QVector<QSharedPointer<RangePo>> rangeVect,
                           QObject *parent = nullptr)
      : QAbstractTableModel(parent), m_data(rangeVect) {}

  /*================== 只读接口 ==================*/
  int rowCount(const QModelIndex &) const override { return m_data.size(); }
  int columnCount(const QModelIndex &) const override { return 3; }

  QVariant data(const QModelIndex &idx, int role) const override {
    if (!idx.isValid() || (role != Qt::DisplayRole && role != Qt::EditRole))
      return {};
    auto r = m_data.at(idx.row());
    switch (idx.column()) {
      case 0:
        return r->m_minValue;
      case 1:
        return r->m_maxValue;
      case 2:
        return r->m_label;
    }
    return {};
  }

  QVariant headerData(int section, Qt::Orientation ori,
                      int role) const override {
    if (ori == Qt::Horizontal && role == Qt::DisplayRole) {
      static const QStringList heads{tr("最小值"), tr("最大值"), tr("标签")};
      return heads.value(section);
    }
    return QAbstractTableModel::headerData(section, ori, role);
  }

  Qt::ItemFlags flags(const QModelIndex &idx) const override {
    if (!idx.isValid()) return Qt::NoItemFlags;
    return Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable;
  }

  /*================== 可写接口 ==================*/
  bool setData(const QModelIndex &idx, const QVariant &v, int role) override {
    if (!idx.isValid() || role != Qt::EditRole) return false;
    auto r = m_data[idx.row()];
    switch (idx.column()) {
      case 0:
        r->m_minValue = v.toDouble();
        break;
      case 1:
        r->m_maxValue = v.toDouble();
        break;
      case 2:
        r->m_label = v.toString();
        break;
      default:
        return false;
    }
    emit dataChanged(idx, idx, {Qt::DisplayRole, Qt::EditRole});
    return true;
  }

  /*================== 行插入 / 删除 ==================*/
  bool insertRows(int row, int count, const QModelIndex &parent = {}) override {
    if (row < 0 || row > m_data.size() || count <= 0) return false;
    beginInsertRows(parent, row, row + count - 1);
    // for (int i = 0; i < count; ++i) m_data.insert(row, new RangePo());
    endInsertRows();
    return true;
  }

  bool removeRows(int row, int count, const QModelIndex &parent = {}) override {
    if (row < 0 || row + count > m_data.size() || count <= 0) return false;
    beginRemoveRows(parent, row, row + count - 1);
    for (int i = 0; i < count; ++i) m_data.removeAt(row);
    endRemoveRows();
    return true;
  }

 private:
  QVector<QSharedPointer<RangePo>> m_data;
};

#endif  // RANGEMODEL_H
