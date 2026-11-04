#ifndef CALIBRATIONBINDINGPO_H
#define CALIBRATIONBINDINGPO_H

#include "../base/APo.h"
#include "ItemPo.h"
#include "RangePo.h"

// One binding for each supported sub-item x sample-type combination.
// Unbound combinations are represented by absence of a binding.
class APP_DLL_EXPORT CalibrationBindingPo : public APo {
  QX_PERSISTABLE_HPP(CalibrationBindingPo)
public:
  double m_dilutionFactor = 1.0;
  ItemPtr m_itemPtr;
  SubItemPtr m_subItemPtr;
  SampTypePtr m_sampTypePtr;
  FittingPtr m_fittingPtr;
  RangeProfilePtr m_rangeProfilePtr;
};

QX_REGISTER_HPP_PO(CalibrationBindingPo, APo, 0)
#endif // CALIBRATIONBINDINGPO_H
