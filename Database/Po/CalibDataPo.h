#ifndef CALIBDATAPO_H
#define CALIBDATAPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemPo.h"

class APP_DLL_EXPORT CalibDataPo : public APo {
  QX_PERSISTABLE_HPP(CalibDataPo)
 public:
  // long m_id;
  double m_reaction; /** 反应度 **/
  double m_density;  /** 浓度 **/
  // double m_calcDensity; /** 计算浓度 **/
  // double m_offset;      /** 偏差 **/

  ItemPtr m_itemPtr; /** 所属项目 **/
};

QX_REGISTER_HPP_PO(CalibDataPo, APo, 0)

#endif  // CALIBDATAPO_H
