#include "BindingPo.h"
#include "FittingPo.h"
#include "SubItemPo.h"
#include "SampTypePo.h"
#include "RangeProfilePo.h"
#include <QxOrm_Impl.h>
#include "../base/precompiled.h"
QX_REGISTER_CPP_PO(BindingPo)
QX_PERSISTABLE_CPP(BindingPo)

namespace qx {
template <> void register_class(QxClass<BindingPo> &t) {
  t.setName("d_calibration_binding");
  t.data(&BindingPo::m_dilutionFactor, "dilution_factor");
  t.relationManyToOne(&BindingPo::m_itemPtr, "item_id");
  t.relationManyToOne(&BindingPo::m_subItemPtr, "sub_item_id");
  t.relationManyToOne(&BindingPo::m_sampTypePtr, "samp_type_id");
  t.relationManyToOne(&BindingPo::m_fittingPtr, "fitting_id");
  t.relationManyToOne(&BindingPo::m_rangeProfilePtr, "range_profile_id");
}
} // namespace qx
