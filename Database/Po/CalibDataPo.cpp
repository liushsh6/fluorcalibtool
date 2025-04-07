#include "CalibDataPo.h"

#include <QxOrm_Impl.h>

QX_REGISTER_CPP_PO(CalibDataPo)
// 用于将某个C++类声明为可以持久化的对象
QX_PERSISTABLE_CPP(CalibDataPo)

namespace qx {

template <>
void register_class(QxClass<CalibDataPo> &t) {
  t.setName("t_calib_data");

  t.data(&CalibDataPo::m_reaction, "reaction");
  t.data(&CalibDataPo::m_density, "density");
  // t.data(&CalibDataPo::m_calcDensity, "calc_density");
  // t.data(&CalibDataPo::m_offset, "offset");

  t.relationManyToOne(&CalibDataPo::m_itemPtr, "calib_data_id");
}

}  // namespace qx
