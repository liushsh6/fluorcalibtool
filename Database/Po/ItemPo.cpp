#include "ItemPo.h"

#include <QxOrm_Impl.h>

#include "CalibDataPo.h"
#include "Database/Base/precompiled.h"
#include "RangePo.h"
#include "SampPo.h"

QX_REGISTER_CPP_PO(ItemPo)
QX_PERSISTABLE_CPP(ItemPo)

namespace qx {

template <>
void register_class(QxClass<ItemPo> &t) {
  t.setName("t_item");

  t.data(&ItemPo::m_itemType, "item_type");

  t.data(&ItemPo::m_name, "name");
  t.data(&ItemPo::m_unit, "unit");
  t.data(&ItemPo::m_decimal, "decimal");
  t.data(&ItemPo::m_calcType, "calc_type");
  t.data(&ItemPo::m_lineMin, "line_min");
  t.data(&ItemPo::m_lineMax, "line_max");

  t.data(&ItemPo::m_isDelete, "is_delete");

  t.relationManyToOne(&ItemPo::m_itemGroupPtr, "item_group_id");
  t.relationOneToMany(&ItemPo::m_rangePtrVect, "list_range", "item_id");
  t.relationOneToMany(&ItemPo::m_sampPtrVect, "list_samp", "item_id");
}

}  // namespace qx
