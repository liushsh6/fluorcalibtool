#include "CalibrationBindingPo.h"
#include "FittingPo.h"
#include "SubItemPo.h"
#include "SampTypePo.h"
#include "RangeProfilePo.h"
#include <QxOrm_Impl.h>
#include "../base/precompiled.h"
QX_REGISTER_CPP_PO(CalibrationBindingPo)
QX_PERSISTABLE_CPP(CalibrationBindingPo)

namespace qx {
template <> void register_class(QxClass<CalibrationBindingPo> &t) {
  t.setName("d_calibration_binding");
  t.data(&CalibrationBindingPo::m_dilutionFactor, "dilution_factor");
  t.relationManyToOne(&CalibrationBindingPo::m_itemPtr, "item_id");
  t.relationManyToOne(&CalibrationBindingPo::m_subItemPtr, "sub_item_id");
  t.relationManyToOne(&CalibrationBindingPo::m_sampTypePtr, "samp_type_id");
  t.relationManyToOne(&CalibrationBindingPo::m_fittingPtr, "fitting_id");
  t.relationManyToOne(&CalibrationBindingPo::m_rangeProfilePtr, "range_profile_id");
}
} // namespace qx
