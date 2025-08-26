#ifndef ITEMMODEL_H
#define ITEMMODEL_H

#include <QAbstractTableModel>

#include "Database/Po/ItemPo.h"
#include "Public/ModelProxy/Model/PoModel.h"

class ItemModel : public QAbstractTableModel {
  Q_OBJECT
 public:
  explicit ItemModel(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  int columnCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index,
                int role = Qt::DisplayRole) const override;
  QVariant headerData(int section, Qt::Orientation orientation,
                      int role) const override;
  Qt::ItemFlags flags(const QModelIndex& index) const override;
  bool setData(const QModelIndex& index, const QVariant& value,
               int role = Qt::EditRole) override;

 public:
  void pushBack(const ItemPtr& po);   // 插入（显示在第一行）
  void removeRowPersistent(int row);  // 删除并同步数据库（级联）
  ItemPtr atRow(int row) const;       // 行 → 对象
  void setRowItem(int row, ItemPtr ptr);

  void fetchAll();  // 从数据库读取全部
  void saveAll();   // 保存全部

 private:
  inline int realIndex(int row) const { return m_model.size() - 1 - row; }

  QVector<ItemPtr> m_model;
  qx_query m_queryCdi;  // 查询条件
};

#endif  // ITEMMODEL_H
