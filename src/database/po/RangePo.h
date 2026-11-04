#ifndef RANGEPO_H
#define RANGEPO_H

#include <QObject>

#include "../base/APo.h"
#include "SubItemPo.h"

class CalibrationBindingPo;
typedef QSharedPointer<CalibrationBindingPo> CalibrationBindingPtr;

class APP_DLL_EXPORT RangePo {
  // QX_PERSISTABLE_HPP(RangePo)

 public:
  ~RangePo() { LOG_DEBUG << "~RangePo()"; }

 public:
  long m_id;
  float m_minValue; /** 最小值 **/
  float m_maxValue; /** 最大值 **/
  QString m_label;  /** 标签 **/
  bool m_isNormal = false; /** 是否为所属子项目的正常范围 **/

  SubItemPtr m_subItemPtr; /** 项目默认范围模板 **/
  CalibrationBindingPtr m_bindingPtr; /** 组合独立参考范围 **/
};

QX_REGISTER_HPP_PO(RangePo, qx::trait::no_base_class_defined, 0)

#endif  // RANGEPO_H
