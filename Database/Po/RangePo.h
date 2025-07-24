#ifndef RANGEPO_H
#define RANGEPO_H

#include <QObject>

#include "../Base/APo.h"
#include "SubItemPo.h"

class APP_DLL_EXPORT RangePo {
  // QX_PERSISTABLE_HPP(RangePo)
 public:
  long m_id;
  double m_minValue; /** 最小值 **/
  double m_maxValue; /** 最大值 **/
  QString m_label;   /** 标签 **/

  bool m_isDelete;

  SubItemPtr m_itemPtr; /** 所属项目 **/
};

QX_REGISTER_HPP_PO(RangePo, qx::trait::no_base_class_defined, 0)

#endif  // RANGEPO_H
