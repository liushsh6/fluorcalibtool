#include "SubItemPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"
#include "RangePo.h"

QX_REGISTER_CPP_PO(SubItemPo)
QX_PERSISTABLE_CPP(SubItemPo)

namespace qx {

template <> void register_class(QxClass<SubItemPo> &t) {
  t.setName("t_sub_item");

  // t.data(&SubItemPo::m_itemType, "item_type");

  t.data(&SubItemPo::m_name, "name");
  t.data(&SubItemPo::m_unit, "unit");
  t.data(&SubItemPo::m_decimal, "decimal");
  // t.data(&SubItemPo::m_calcType, "calc_type");

  t.data(&SubItemPo::m_p1, "p1");
  t.data(&SubItemPo::m_p2, "p2");
  t.data(&SubItemPo::m_p3, "p3");
  t.data(&SubItemPo::m_formulaType, "formula_type");

  t.relationManyToOne(&SubItemPo::m_itemPtr, "item_id");
  t.relationOneToMany(&SubItemPo::m_rangePtrVect, "list_range", "sub_item_id");
}

} // namespace qx
