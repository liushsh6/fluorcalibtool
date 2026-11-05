#include "FittPointPo.h"

#include <QxOrm_Impl.h>

#include "../base/precompiled.h"

QX_REGISTER_CPP_PO(FittPointPo)
QX_PERSISTABLE_CPP(FittPointPo)

namespace qx {

template <>
void register_class(QxClass<FittPointPo> &t) {
  t.setName("d_fitt_point");

  // t.data(&FittPoint::m_sampIndex, "samp_index");
  t.data(&FittPointPo::m_solubility, "solubility");
  t.data(&FittPointPo::m_reactivity, "reactivity");
  t.data(&FittPointPo::m_sortOrder, "sort_order");

  t.relationManyToOne(&FittPointPo::m_fittingPtr, "fitting_id");
}

}  // namespace qx
