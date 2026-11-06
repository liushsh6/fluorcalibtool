#pragma once
#include "database/store/ItemRepository.h"
#include <QAbstractTableModel>

// The home page holds summaries only; loading an editor is a session action.
class ItemModel : public QAbstractTableModel {
  Q_OBJECT
public:
  explicit ItemModel(QObject *parent = nullptr);
  explicit ItemModel(ItemRepository &repository, QObject *parent = nullptr);
  int rowCount(const QModelIndex &parent = {}) const override;
  int columnCount(const QModelIndex &parent = {}) const override;
  QVariant data(const QModelIndex &index,
                int role = Qt::DisplayRole) const override;
  QVariant headerData(int section, Qt::Orientation orientation,
                      int role) const override;
  Qt::ItemFlags flags(const QModelIndex &index) const override;
  const ItemSummary *summaryAt(int row) const;
  bool removeSummary(int row, QString *error = nullptr);
  void setPageSize(int size);
  int pageSize() const { return m_pageSize; }
  int currentPage() const { return m_currentPage; }
  int pageCount() const {
    return int((m_totalRows + m_pageSize - 1) / m_pageSize);
  }
  qint64 totalRowCount() const { return m_totalRows; }
  void goToPage(int index);
  void nextPage();
  void prevPage();
  void firstPage();
  void lastPage();
  void refresh();
  void fetchFirstPage();
signals:
  void pageChanged(int currentPage, int pageCount, qint64 totalRows);
  void queryFailed(QString error);

private:
  bool loadPage(int index);
  ItemRepository *
      m_repository; // 借用的试剂仓储；负责分页查询与删除，生命周期须覆盖此模型。
  QVector<ItemSummary>
      m_summaries;        // 当前页的试剂摘要，不含完整编辑数据或波形正文。
  int m_pageSize = 20;    // 每页最多显示的摘要条数，设置时保证至少为 1。
  int m_currentPage = 0;  // 当前页的零基索引，首页为 0。
  qint64 m_totalRows = 0; // 最近一次查询得到的试剂总数，用于计算页数。
};
