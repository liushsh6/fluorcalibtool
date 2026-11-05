#ifndef POMODEL_H
#define POMODEL_H

#include <QxOrm.h>

#include <QAbstractTableModel>
#include <QItemSelection>
#include <QVector>
#include <QObject>
#include <QVariant>
#include <type_traits>

class AbstractPoModel : public QAbstractTableModel {
public:
  AbstractPoModel(QObject *parent = nullptr) : QAbstractTableModel(parent) {}
  virtual ~AbstractPoModel() {}

  // 数据总数量
  virtual long totalCount() = 0;
  //  virtual long totalRelationCount() = 0;

  // 更新模型
  virtual void updateModel(long onePagerNum, long curPagerNum) = 0;

  // 列宽数据
  virtual QVector<int> columnsWidth() = 0;

  // 缓存当前页
  virtual void cacheSelectPo(int curPagerNum, const QItemSelection &selected,
                             const QItemSelection &deselected) {};
  // 获取指定页选中的行
  virtual void getSelectRows(int curPagerNum, QVector<int> &rows) {};

  // 选中行的数量
  virtual quint32 selectCount() const = 0;

};

#endif // POMODEL_H
