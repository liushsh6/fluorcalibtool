#ifndef DBUTIL_H
#define DBUTIL_H

#include <QSqlError>

#include "Public/Utils/MacrosLog.h"

namespace qx {

// 创建表
template <class PO>
QSqlError createTable() {
  return QSqlError();
}

///////////////////////////////////////////////////
/// 初始化数据
template <class PO>
QVector<PO> &default_data();

template <class PO>
void initData() {
  long num = qx::dao::count<PO>();
  if (num <= 0) {
    QVector<PO> &vect = default_data<PO>();
    QSqlError error = qx::dao::insert(vect);
    LOG_DEBUG << "qx::dao::insert(vect) " << error.type() << vect.size();
  }
}

}  // namespace qx

#endif  // DBUTIL_H
