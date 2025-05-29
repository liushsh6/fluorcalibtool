#include "CalibDataPo.h"

#include <QxOrm_Impl.h>

#include "Database/Base/precompiled.h"

QX_REGISTER_CPP_PO(CalibDataPo)
QX_PERSISTABLE_CPP(CalibDataPo)

namespace qx {

template <>
void register_class(QxClass<CalibDataPo> &t) {
  t.setName("d_calib_data");

  t.data(&CalibDataPo::m_reaction, "reaction");
  t.data(&CalibDataPo::m_density, "density");

  t.relationManyToOne(&CalibDataPo::m_sampPtr, "samp_id");
}

}  // namespace qx
