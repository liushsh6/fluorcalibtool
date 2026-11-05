#ifndef RANGEPO_H
#define RANGEPO_H

#include <QObject>
#include <QVector>

#include "../base/APo.h"
#include <QSharedPointer>
#include "utils/MacrosLog.h"

class RangeProfilePo;

class APP_DLL_EXPORT RangePo {
  // QX_PERSISTABLE_HPP(RangePo)

 public:
  ~RangePo() { LOG_DEBUG << "~RangePo()"; }

 public:
  long m_id = -1;
  quint32 m_sortOrder = 0;
  quint32 m_resultCode = 0;
  float m_minValue; /** 最小值 **/
  float m_maxValue; /** 最大值 **/
  QString m_label;  /** 标签 **/
  bool m_isNormal = false; /** 是否为所属配置的正常参考区间 **/

  QSharedPointer<RangeProfilePo> m_rangeProfilePtr; /** 所属共享参考范围配置 **/
};

typedef QSharedPointer<RangePo> RangePtr;
typedef QVector<RangePtr> RangePtrVect;

QX_REGISTER_HPP_PO(RangePo, qx::trait::no_base_class_defined, 0)

#endif  // RANGEPO_H
