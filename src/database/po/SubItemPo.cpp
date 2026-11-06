#include "SubItemPo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(SubItemPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(SubItemPo)

namespace qx {
template <> void register_class(QxClass<SubItemPo> &t) {
  t.setName("t_sub_item");
  t.id(&SubItemPo::id, "id");
  t.data(&SubItemPo::itemId, "item_id");
  t.data(&SubItemPo::name, "name");
  t.data(&SubItemPo::unit, "unit");
  t.data(&SubItemPo::decimal, "decimal");
  t.data(&SubItemPo::hideConcentration, "hide_concentration");
  t.data(&SubItemPo::p1, "p1");
  t.data(&SubItemPo::p2, "p2");
  t.data(&SubItemPo::p3, "p3");
  t.data(&SubItemPo::formulaType, "formula_type");
}
} // namespace qx
