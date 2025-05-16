#include "SampTypePo.h"

#include <QxOrm_Impl.h>

#include "Database/Base/precompiled.h"
#include "SampPo.h"

QX_REGISTER_CPP_PO(SampTypePo)
QX_PERSISTABLE_CPP(SampTypePo)

namespace qx {

template <>
void register_class(QxClass<SampTypePo> &t) {
  t.setName("t_samp_type");

  // t.data(&SampTypePo::m_sampIndex, "samp_index");
  t.data(&SampTypePo::m_sampType, "samp_type");

  t.data(&SampTypePo::m_isDelete, "is_delete");

  t.relationManyToOne(&SampTypePo::m_itemGroupPtr, "item_group_id");
  t.relationOneToMany(&SampTypePo::m_sampPtrVect, "list_samp", "samp_id");
}
}  // namespace qx
