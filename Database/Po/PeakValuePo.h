#ifndef PEAKVALUEPO_H
#define PEAKVALUEPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemGroupPo.h"

class APP_DLL_EXPORT PeakValuePo {
  // QX_PERSISTABLE_HPP(PeakValuePo)

 public:
  enum PeakType { PT_C = 0, PT_T1, PT_T2, PT_T3 };

 public:
  long m_id;
  PeakType m_peakType; /** 峰值类型 **/
  quint32 m_startPos;  /** 起始位 **/
  quint32 m_endPos;    /** 结束位 **/
  quint32 m_number;    /** 取值数量 **/
  // quint32 m_defauPos;  /** 默认位置 **/

  bool m_isDelete;

  ItemGroupPtr m_itemGroupPtr; /** 所属项目组 **/
};

QX_REGISTER_HPP_PO(PeakValuePo, qx::trait::no_base_class_defined, 0)

#endif  // PEAKVALUEPO_H
