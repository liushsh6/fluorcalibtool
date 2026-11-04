#include "ItemPo.h"

#include <QxOrm_Impl.h>

#include <algorithm>

#include "../base/precompiled.h"
#include "PeakPo.h"
#include "FittingPo.h"
#include "CalibrationBindingPo.h"
#include "RangeProfilePo.h"
#include "SampTypePo.h"
#include "SubItemPo.h"

QX_REGISTER_CPP_PO(ItemPo)
QX_PERSISTABLE_CPP(ItemPo)

namespace qx {

template <> void register_class(QxClass<ItemPo> &t) {
  t.setName("t_item");

  t.data(&ItemPo::m_deviceType, "device_type");

  t.data(&ItemPo::m_code, "code");
  t.data(&ItemPo::m_name, "name");

  t.data(&ItemPo::m_batchNumber, "batch_number");
  t.data(&ItemPo::m_serialNumber, "serial_number");
  t.data(&ItemPo::m_expiration, "expiration");

  t.data(&ItemPo::m_isRemoveBase, "is_remove_base");
  t.data(&ItemPo::m_incubationTime, "incubation_time");
  t.data(&ItemPo::m_peakAlgor, "peak_calc_method");

  t.data(&ItemPo::m_isToTop, "is_to_top");
  t.data(&ItemPo::m_topThreshold, "top_threshold");
  t.data(&ItemPo::m_isToBottom, "is_to_bottom");
  t.data(&ItemPo::m_bottomThreshold, "bottom_threshold");
  t.data(&ItemPo::m_topPeakType, "top_peak_type");
  t.data(&ItemPo::m_bottomPeakType, "bottom_peak_type");

  t.data(&ItemPo::m_collectingPoints, "collecting_points");

  t.relationOneToMany(&ItemPo::m_peakPtrVect, "list_peak", "item_id");
  t.relationOneToMany(&ItemPo::m_subItemPtrVect, "list_subitem", "item_id");
  t.relationOneToMany(&ItemPo::m_sampTypePtrVect, "list_samp_type", "item_id");
  t.relationOneToMany(&ItemPo::m_fittingPtrVect, "list_fitting", "item_id");
  // Persist reusable profiles before the bindings which reference them.
  t.relationOneToMany(&ItemPo::m_rangeProfilePtrVect, "list_range_profile", "item_id");
  t.relationOneToMany(&ItemPo::m_bindingPtrVect, "list_binding", "item_id");
}

} // namespace qx
