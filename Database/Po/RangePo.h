#ifndef RANGEPO_H
#define RANGEPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemPo.h"

class APP_DLL_EXPORT RangePo : public APo {
  QX_PERSISTABLE_HPP(RangePo)
 public:
  double m_minValue; /** 最小值 **/
  double m_maxValue; /** 最大值 **/
  QString m_label;   /** 标签 **/

  bool m_isDelete;

  ItemPtr m_itemPtr; /** 所属项目 **/
};

QX_REGISTER_HPP_PO(RangePo, APo, 0)

#endif  // RANGEPO_H
