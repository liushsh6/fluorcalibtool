#include "PeakPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"

QX_REGISTER_CPP_PO(PeakPo)
// QX_PERSISTABLE_CPP(PeakPo)

namespace qx {

template <>
void register_class(QxClass<PeakPo> &t) {
  t.setName("d_peak_value");

  t.id(&PeakPo::m_id, "id");

  t.data(&PeakPo::m_peakType, "peak_type");
  t.data(&PeakPo::m_startPos, "start_pos");
  t.data(&PeakPo::m_endPos, "end_pos");
  t.data(&PeakPo::m_number, "number");

  t.data(&PeakPo::m_isDelete, "is_delete");

  t.relationManyToOne(&PeakPo::m_ItemPtr, "item_group_id");
}

}  // namespace qx
