#include "SubItemPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"
#include "RangePo.h"
#include "FittingPo.h"

QX_REGISTER_CPP_PO(SubItemPo)
QX_PERSISTABLE_CPP(SubItemPo)

namespace qx {

template <>
void register_class(QxClass<SubItemPo> &t) {
  t.setName("t_sub_item");

  t.data(&SubItemPo::m_itemType, "item_type");

  t.data(&SubItemPo::m_name, "name");
  t.data(&SubItemPo::m_unit, "unit");
  t.data(&SubItemPo::m_decimal, "decimal");
  t.data(&SubItemPo::m_calcType, "calc_type");
  t.data(&SubItemPo::m_lineMin, "line_min");
  t.data(&SubItemPo::m_lineMax, "line_max");

  // t.data(&SubItemPo::m_isDelete, "is_delete");

  t.relationManyToOne(&SubItemPo::m_ItemPtr, "item_group_id");
  t.relationOneToMany(&SubItemPo::m_rangePtrVect, "list_range", "item_id");
  t.relationOneToMany(&SubItemPo::m_sampPtrVect, "list_samp", "item_id");
}

}  // namespace qx
