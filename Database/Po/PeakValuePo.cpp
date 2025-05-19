#include "PeakValuePo.h"

#include <QxOrm_Impl.h>

#include "Database/Base/precompiled.h"

QX_REGISTER_CPP_PO(PeakValuePo)
// QX_PERSISTABLE_CPP(PeakValuePo)

namespace qx {

template <>
void register_class(QxClass<PeakValuePo> &t) {
  t.setName("t_peak_value");

  t.id(&PeakValuePo::m_id, "id");

  t.data(&PeakValuePo::m_peakType, "peak_type");
  t.data(&PeakValuePo::m_startPos, "start_pos");
  t.data(&PeakValuePo::m_endPos, "end_pos");
  // t.data(&PeakValuePo::m_number, "number");

  t.data(&PeakValuePo::m_isDelete, "is_delete");

  t.relationManyToOne(&PeakValuePo::m_itemGroupPtr, "item_group_id");
}

}  // namespace qx
