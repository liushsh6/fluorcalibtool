#include "ItemPo.h"

#include <QxOrm_Impl.h>

#include "Database/Po/CalibDataPo.h"
#include "Database/Po/RangePo.h"

QX_REGISTER_CPP_PO(ItemPo)
QX_PERSISTABLE_CPP(ItemPo)

namespace qx {

template <>
void register_class(QxClass<ItemPo> &t) {
  t.setName("t_item");

  // t.id(&ItemPo::m_id, "id");
  t.data(&ItemPo::m_itemType, "item_type");

  t.data(&ItemPo::m_name, "name");
  t.data(&ItemPo::m_unit, "unit");
  t.data(&ItemPo::m_decimal, "decimal");
  t.data(&ItemPo::m_calcType, "calc_type");
  t.data(&ItemPo::m_lineMin, "line_min");
  t.data(&ItemPo::m_lineMax, "line_max");

  t.data(&ItemPo::m_calParam, "cal_param");

  t.data(&ItemPo::m_isDelete, "is_delete");

  t.relationManyToOne(&ItemPo::m_itemGroupPtr, "item_id");
  t.relationOneToMany(&ItemPo::m_rangePtrVect, "list_range", "range_id");
  t.relationOneToMany(&ItemPo::m_calibDataPtrVect, "list_calib_data",
                      "calib_data_id");

  // m_calibDataPtrVect
}

}  // namespace qx
