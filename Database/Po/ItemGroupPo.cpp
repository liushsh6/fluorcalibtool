#include "ItemGroupPo.h"

#include <QxOrm_Impl.h>

#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"

QX_REGISTER_CPP_PO(ItemGroupPo)
// 用于将某个C++类声明为可以持久化的对象
QX_PERSISTABLE_CPP(ItemGroupPo)

namespace qx {

template <>
void register_class(QxClass<ItemGroupPo> &t) {
  t.setName("t_item_group");

  t.data(&ItemGroupPo::m_deviceType, "device_type");

  t.data(&ItemGroupPo::m_code, "code");
  t.data(&ItemGroupPo::m_name, "name");

  t.data(&ItemGroupPo::m_batchNumber, "batch_number");
  t.data(&ItemGroupPo::m_serialNumber, "serial_number");
  t.data(&ItemGroupPo::m_expiration, "expiration");

  t.data(&ItemGroupPo::m_isRemoveBase, "is_remove_base");
  t.data(&ItemGroupPo::m_incubationTime, "incubation_time");
  t.data(&ItemGroupPo::m_peakAlgor, "peak_calc_methon");

  t.data(&ItemGroupPo::m_isToTop, "is_to_top");
  t.data(&ItemGroupPo::m_topThreshold, "top_threshold");
  t.data(&ItemGroupPo::m_isToBottom, "is_to_bottom");
  t.data(&ItemGroupPo::m_bottomThreshold, "bottom_threshold");

  t.data(&ItemGroupPo::m_sampleType, "sample_type");
  t.data(&ItemGroupPo::m_collectingPoints, "collecting_points");
  t.data(&ItemGroupPo::m_calibMethon, "calib_methon");

  t.relationOneToMany(&ItemGroupPo::m_itemPtrVect, "list_item", "item_id");
  t.relationOneToMany(&ItemGroupPo::m_peakValuePtrVect, "list_peak_value",
                      "peak_value_id");
}

}  // namespace qx
