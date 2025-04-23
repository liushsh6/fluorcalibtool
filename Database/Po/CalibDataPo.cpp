#include "CalibDataPo.h"

#include <QxOrm_Impl.h>

#include "Database/Base/precompiled.h"

QX_REGISTER_CPP_PO(CalibDataPo)
QX_PERSISTABLE_CPP(CalibDataPo)

namespace qx {

template <>
void register_class(QxClass<CalibDataPo> &t) {
  t.setName("t_calib_data");

  // t.id(&CalibDataPo::m_id, "id");
  t.data(&CalibDataPo::m_reaction, "reaction");
  t.data(&CalibDataPo::m_density, "density");
  // t.data(&CalibDataPo::m_calcDensity, "calc_density");
  // t.data(&CalibDataPo::m_offset, "offset");

  t.relationManyToOne(&CalibDataPo::m_itemPtr, "calib_data_id");
}

}  // namespace qx
