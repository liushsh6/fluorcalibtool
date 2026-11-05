#include "RangeProfilePo.h"
#include "RangePo.h"
#include <QxOrm_Impl.h>
#include "../base/precompiled.h"

QX_REGISTER_CPP_PO(RangeProfilePo)
QX_PERSISTABLE_CPP(RangeProfilePo)

namespace qx {
template <> void register_class(QxClass<RangeProfilePo> &t) {
  t.setName("d_range_profile");
  t.data(&RangeProfilePo::m_name, "name");
  t.relationManyToOne(&RangeProfilePo::m_itemPtr, "item_id");
  t.relationOneToMany(&RangeProfilePo::m_rangePtrVect,
                      "list_profile_ranges", "range_profile_id");
}
} // namespace qx
