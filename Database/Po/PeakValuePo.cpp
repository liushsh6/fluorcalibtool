#include "PeakValuePo.h"

#include <QxOrm_Impl.h>

QX_REGISTER_CPP_PO(PeakValuePo)
// 用于将某个C++类声明为可以持久化的对象
QX_PERSISTABLE_CPP(PeakValuePo)

namespace qx {

template <>
void register_class(QxClass<PeakValuePo> &t) {
  t.setName("t_peak_value");

  t.data(&PeakValuePo::m_peakType, "peak_type");
  t.data(&PeakValuePo::m_startPos, "start_pos");
  t.data(&PeakValuePo::m_endPos, "end_pos");
  t.data(&PeakValuePo::m_number, "number");

  t.data(&PeakValuePo::m_isDelete, "is_delete");

  t.relationManyToOne(&PeakValuePo::m_itemGroupPtr, "peak_value_id");
}

}  // namespace qx
