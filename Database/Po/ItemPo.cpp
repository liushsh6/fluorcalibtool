#include "ItemPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"
#include "SubItemPo.h"
#include "PeakPo.h"
#include "SampTypePo.h"

QX_REGISTER_CPP_PO(ItemPo)
// 用于将某个C++类声明为可以持久化的对象
QX_PERSISTABLE_CPP(ItemPo)

namespace qx {

template <>
void register_class(QxClass<ItemPo> &t) {
  t.setName("t_item_group");

  t.data(&ItemPo::m_deviceType, "device_type");

  t.data(&ItemPo::m_code, "code");
  t.data(&ItemPo::m_name, "name");

  t.data(&ItemPo::m_batchNumber, "batch_number");
  t.data(&ItemPo::m_serialNumber, "serial_number");
  t.data(&ItemPo::m_expiration, "expiration");

  t.data(&ItemPo::m_isRemoveBase, "is_remove_base");
  t.data(&ItemPo::m_incubationTime, "incubation_time");
  t.data(&ItemPo::m_peakAlgor, "peak_calc_methon");

  t.data(&ItemPo::m_isToTop, "is_to_top");
  t.data(&ItemPo::m_topThreshold, "top_threshold");
  t.data(&ItemPo::m_isToBottom, "is_to_bottom");
  t.data(&ItemPo::m_bottomThreshold, "bottom_threshold");

  t.data(&ItemPo::m_collectingPoints, "collecting_points");

  t.relationOneToMany(&ItemPo::m_itemPtrVect, "list_item",
                      "item_group_id");
  t.relationOneToMany(&ItemPo::m_sampTypePtrVect, "list_samp_type",
                      "item_group_id");
  t.relationOneToMany(&ItemPo::m_peakValuePtrVect, "list_peak_value",
                      "item_group_id");
}

}  // namespace qx
