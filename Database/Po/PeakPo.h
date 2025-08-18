#ifndef PEAKPO_H
#define PEAKPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemPo.h"

class APP_DLL_EXPORT PeakPo {
  // QX_PERSISTABLE_HPP(PeakPo)

 public:
  ~PeakPo() { LOG_DEBUG << "~PeakPo()"; }

 public:
  long m_id;
  PeakType m_peakType; /** 峰值类型 **/

  quint32 m_startPos; /** 起始位 **/
  quint32 m_endPos;   /** 结束位 **/
  quint32 m_number;   /** 取值数量 **/

  ItemPtr m_itemPtr; /** 所属项目组 **/
};

QX_REGISTER_HPP_PO(PeakPo, qx::trait::no_base_class_defined, 0)

#endif  // PEAKPO_H
