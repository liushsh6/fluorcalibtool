#ifndef RANGEPROFILEPO_H
#define RANGEPROFILEPO_H

#include "../base/APo.h"
#include "ItemPo.h"
#include "RangePo.h"

// Reusable reference-range specification owned by a single reagent item.
// Every project x sample binding references exactly one profile.
class APP_DLL_EXPORT RangeProfilePo : public APo {
  QX_PERSISTABLE_HPP(RangeProfilePo)
public:
  QString m_name;
  ItemPtr m_itemPtr;
  RangePtrVect m_rangePtrVect;
};

QX_REGISTER_HPP_PO(RangeProfilePo, APo, 0)
#endif // RANGEPROFILEPO_H
