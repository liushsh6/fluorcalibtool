#include "SubItemPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"
#include "FittingPo.h"
#include "RangePo.h"

QX_REGISTER_CPP_PO(SubItemPo)
QX_PERSISTABLE_CPP(SubItemPo)

namespace qx {

template <>
void register_class(QxClass<SubItemPo> &t) {
  t.setName("t_sub_item");

  // t.data(&SubItemPo::m_itemType, "item_type");

  t.data(&SubItemPo::m_name, "name");
  t.data(&SubItemPo::m_unit, "unit");
  t.data(&SubItemPo::m_decimal, "decimal");
  t.data(&SubItemPo::m_calcType, "calc_type");
  t.data(&SubItemPo::m_lineMin, "line_min");
  t.data(&SubItemPo::m_lineMax, "line_max");

  t.relationManyToOne(&SubItemPo::m_itemPtr, "item_id");
  t.relationOneToMany(&SubItemPo::m_rangePtrVect, "list_range", "sub_item_id");
  t.relationOneToMany(&SubItemPo::m_fittingPtrVect, "list_fitting",
                      "sub_item_id");
}

}  // namespace qx
