#include "SampTypePo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"

QX_REGISTER_CPP_PO(SampTypePo)
QX_PERSISTABLE_CPP(SampTypePo)

namespace qx {

template <>
void register_class(QxClass<SampTypePo> &t) {
  t.setName("t_samp_type");

  t.data(&SampTypePo::m_sampType, "samp_type");

  t.relationManyToOne(&SampTypePo::m_itemPtr, "item_id");
}
}  // namespace qx

