#ifndef BINDINGPO_H
#define BINDINGPO_H

#include "../base/APo.h"
#include "ItemPo.h"
#include "RangePo.h"

// One binding for each supported sub-item x sample-type combination.
// Drafts may have either fitting or range selected; neither means no row.
// QR export requires both selections for every combination.
class APP_DLL_EXPORT BindingPo : public APo {
  QX_PERSISTABLE_HPP(BindingPo)
public:
  ItemPtr m_itemPtr;
  SubItemPtr m_subItemPtr;
  SampTypePtr m_sampTypePtr;
  FittingPtr m_fittingPtr;
  RangeProfilePtr m_rangeProfilePtr;
};

QX_REGISTER_HPP_PO(BindingPo, APo, 0)
#endif // BINDINGPO_H
