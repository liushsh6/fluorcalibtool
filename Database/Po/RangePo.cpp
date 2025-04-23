#include "RangePo.h"

#include <QxOrm_Impl.h>

#include "Database/Base/precompiled.h"

QX_REGISTER_CPP_PO(RangePo)
// QX_PERSISTABLE_CPP(RangePo)

namespace qx {

template <>
void register_class(QxClass<RangePo> &t) {
  t.setName("t_range");

  t.id(&RangePo::m_id, "id");
  t.data(&RangePo::m_maxValue, "max_value");
  t.data(&RangePo::m_minValue, "min_value");
  t.data(&RangePo::m_label, "label");

  t.data(&RangePo::m_isDelete, "is_delete");

  t.relationManyToOne(&RangePo::m_itemPtr, "range_id");
}

}  // namespace qx
