#include "RangePo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(RangePo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(RangePo)

namespace qx {
template <> void register_class(QxClass<RangePo> &t) {
  t.setName("t_range");
  t.id(&RangePo::id, "id");
  t.data(&RangePo::profileId, "range_profile_id");
  t.data(&RangePo::minValue, "min_value");
  t.data(&RangePo::maxValue, "max_value");
  t.data(&RangePo::label, "label");
  t.data(&RangePo::isNormal, "is_normal");
  t.data(&RangePo::tag, "tag");
}
} // namespace qx
