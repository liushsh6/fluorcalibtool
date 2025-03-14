#ifndef ITEMGROUPMODEL_H
#define ITEMGROUPMODEL_H

#include <QAbstractTableModel>

#include "Database/Po/ItemGroupPo.h"

#if 0
// template <class PO>
class PoModel : public QAbstractTableModel {
  Q_OBJECT
 public:
  explicit PoModel(QObject *parent = nullptr) : QAbstractTableModel{parent} {}

  int rowCount(const QModelIndex &parent = QModelIndex()) const override {
    return m_tables.count();
  }

  int columnCount(const QModelIndex &parent = QModelIndex()) const override {
    return m_tables.isEmpty() ? 0
                              : qx::QxClass<ItemGroupPo>::getSingleton()
                                    ->getDataMemberX()
                                    ->count();
  }

  QVariant data(const QModelIndex &index,
                int role = Qt::DisplayRole) const override {
    auto dataMemberX =
        qx::QxClass<ItemGroupPo>::getSingleton()->getDataMemberX();
    for (int i = 0; i < dataMemberX->count(); i++) {
      auto dataMember = dataMemberX->get(i);
      // auto value = dataMember->getValue(m_tables.at(1));
    }

    if (role == Qt::DisplayRole) {
      // return data.at(index.row()).at(index.column());
    }
    return QVariant();
  }

 private:
  QVector<ItemGroupPo> m_tables;
};

#endif

#endif  // ITEMGROUPMODEL_H
