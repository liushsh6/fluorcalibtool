#ifndef ITEMMODEL_H
#define ITEMMODEL_H

#include <QAbstractTableModel>

#include "database/po/FittingPo.h"
#include "database/po/ItemPo.h"
#include "public/modelproxy/model/PoModel.h"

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
  bool pushBack(const ItemPtr& po,
                QVector<FittingPtr> fittings = QVector<FittingPtr>(),
                QString* errorMessage = nullptr);
  void removeRowPersistent(int row);  // 删除并同步数据库（级联）
  ItemPtr atRow(int row) const;       // 当前页：行 → 对象
  void setRowItem(int row, ItemPtr ptr);  // 当前页：更新行对象

  void clearModel();

  void saveAll();  // 保存当前页（含关联）

  // 分页相关
  void setQuery(const qx_query& q);
  void setPageSize(int sz);
  int pageSize() const { return m_pageSize; }
  int currentPage() const { return m_currentPage; }
  int pageCount() const { return (m_totalRows + m_pageSize - 1) / m_pageSize; }
  qint64 totalRowCount() const { return m_totalRows; }

  void goToPage(int pageIndex);  // 跳转到
  void nextPage();               // 下一页
  void prevPage();               // 上一页
  void firstPage();              // 首页
  void lastPage();               // 尾页
  void refresh();                // 重新加载页

  // 便捷：加载第一页
  void fetchFirstPage();

 signals:
  void pageChanged(int currentPage, int pageCount, qint64 totalRows);

 private:
  inline int realIndex(int row) const { return row; }

  void recalcTotalRows();      // 统计总数
  void loadPage(int pageIdx);  // 按页加载

 private:
  static constexpr int kColumnCount = 7;

  QVector<ItemPtr> m_model;
  qx_query m_queryCdi;  // 查询条件

  int m_pageSize = 20;     // 默认 20
  int m_currentPage = 0;   // 0-based
  qint64 m_totalRows = 0;  // 满足条件的总行数
};

#endif  // ITEMMODEL_H
