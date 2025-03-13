#ifndef RANGEPO_H
#define RANGEPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemPo.h"

class APP_DLL_EXPORT RangePo : public APo {
  QX_PERSISTABLE_HPP(RangePo)
 public:
  double m_maxValue;
  double m_minValue;
  QString m_label;

  ItemPtr m_itemPtr;
};

QX_REGISTER_HPP_PO(RangePo, APo, 0)

#endif  // RANGEPO_H
