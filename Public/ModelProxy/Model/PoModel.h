#ifndef POMODEL_H
#define POMODEL_H

#include <QxOrm.h>

#include <QAbstractTableModel>
#include <QObject>
#include <QVariant>
#include <type_traits>

#include "../Proxy/TableViewProxy.h"
// #include "Db/Base/precompiled.h"
// #include "PoModelFiled.h"
// #include "Utils/EnumShow.h"
#include "Utils/MacrosLog.h"

class AbstractPoModel : public QAbstractTableModel {
 public:
  AbstractPoModel(QObject* parent = nullptr) : QAbstractTableModel(parent) {}
  virtual ~AbstractPoModel() {}

  // 数据总数量
  virtual long totalCount() = 0;
  //  virtual long totalRelationCount() = 0;

  // 更新模型
  virtual void updateModel(long onePagerNum, long curPagerNum) = 0;

  // 列宽数据
  virtual QVector<int> columnsWidth() {};

  // 缓存当前页
  virtual void cacheSelectPo(int curPagerNum, const QItemSelection& selected,
                             const QItemSelection& deselected) {};
  // 获取指定页选中的行
  virtual void getSelectRows(int curPagerNum, QVector<int>& rows) {};

  // 选中行的数量
  virtual quint32 selectCount() const {};

  // 设置代理
  void setProxy(TableViewProxy* proxy) { m_proxy = proxy; }

 protected:
  TableViewProxy* m_proxy = nullptr;
};


#endif  // POMODEL_H
