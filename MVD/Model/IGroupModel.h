#ifndef IGROUPMODEL_H
#define IGROUPMODEL_H

#include <QAbstractTableModel>

#include "Database/Po/ItemGroupPo.h"

class IGroupModel : public QAbstractTableModel {
  Q_OBJECT
 public:
  explicit IGroupModel(QObject *parent = nullptr);

  int rowCount(const QModelIndex &parent = QModelIndex()) const override;
  int columnCount(const QModelIndex &parent = QModelIndex()) const override;
  QVariant data(const QModelIndex &index,
                int role = Qt::DisplayRole) const override;

  QVariant headerData(int section, Qt::Orientation orientation,
                      int role = Qt::DisplayRole) const override;

  Qt::ItemFlags flags(const QModelIndex &index) const override;
  bool setData(const QModelIndex &index, const QVariant &value,
               int role = Qt::EditRole) override;

  // 数据操作
  void pushBack(ItemGroupPtr poPtr);
  void remove(int row);
  ItemGroupPtr atRow(int row);

  void fetchAll();
  void save();

 private:
  std::vector<ItemGroupPtr> m_model;
};

#endif  // IGROUPMODEL_H
