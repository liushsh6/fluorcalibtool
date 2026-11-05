#include "RangePo.h"
#include "RangeProfilePo.h"

#include <QxOrm_Impl.h>

#include "../base/precompiled.h"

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
  t.data(&RangePo::m_isNormal, "is_normal");
  t.data(&RangePo::m_sortOrder, "sort_order");
  t.data(&RangePo::m_resultCode, "result_code");

  t.relationManyToOne(&RangePo::m_rangeProfilePtr, "range_profile_id");
}

}  // namespace qx
