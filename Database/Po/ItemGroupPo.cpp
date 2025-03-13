#include "ItemGroupPo.h"

#include <QxOrm_Impl.h>

QX_REGISTER_CPP_PO(ItemGroupPo)
//用于将某个C++类声明为可以持久化的对象
QX_PERSISTABLE_CPP(ItemGroupPo)

namespace qx {

template <>
void register_class(QxClass<ItemGroupPo> &t) {
  t.setName("t_item_group");

  t.data(&ItemGroupPo::m_batchNumber, "batch_number");
  t.data(&ItemGroupPo::m_serialNumber, "serial_number");
  t.data(&ItemGroupPo::m_expiration, "expiration");
  t.data(&ItemGroupPo::m_code, "code");
  t.data(&ItemGroupPo::m_name, "name");

  t.relationOneToMany(&ItemGroupPo::m_itemPtrVect, "list_item", "item_id");
  t.relationOneToMany(&ItemGroupPo::m_peakValuePtrVect, "list_peak_value",
                      "peak_value_id");
}

}  // namespace qx
