#include "RangeProfilePo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(RangeProfilePo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(RangeProfilePo)

namespace qx {
template <> void register_class(QxClass<RangeProfilePo> &t) {
  t.setName("d_range_profile");
  t.id(&RangeProfilePo::id, "id");
  t.data(&RangeProfilePo::itemId, "item_id");
  t.data(&RangeProfilePo::name, "name");
  t.relationOneToMany(&RangeProfilePo::ranges, "ranges", "range_profile_id");
}
} // namespace qx
