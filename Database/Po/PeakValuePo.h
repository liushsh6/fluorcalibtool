#ifndef PEAKVALUEPO_H
#define PEAKVALUEPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemGroupPo.h"

class APP_DLL_EXPORT PeakValuePo : public APo {
  QX_PERSISTABLE_HPP(PeakValuePo)

 public:
  enum PeakType { PT_X1, PT_X2, PT_X3, PT_X4 };

 public:
  PeakType m_peakType; /** 峰值类型 **/
  quint32 m_startPos;  /** 起始位 **/
  quint32 m_endPos;    /** 结束位 **/
  quint32 m_number;    /** 取值数量 **/

  ItemGroupPtr m_itemGroupPtr; /** 所属项目组 **/
};

QX_REGISTER_HPP_PO(PeakValuePo, APo, 0)

#endif  // PEAKVALUEPO_H
