#include "RawDataPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"
#include "Database/Po/SampTypePo.h"
#include "Database/Po/SubItemPo.h"

QX_REGISTER_CPP_PO(RawDataPo)
QX_PERSISTABLE_CPP(RawDataPo)

namespace qx {

template <>
void register_class(QxClass<RawDataPo> &t) {
  t.setName("d_raw_data");

  t.data(&RawDataPo::m_solubIdx, "solub_idx");

  t.data(&RawDataPo::m_rawData, "raw_data");

  t.relationManyToOne(&RawDataPo::m_itemPtr, "item_id");
  t.relationManyToOne(&RawDataPo::m_subItemPtr, "sub_item_id");
  t.relationManyToOne(&RawDataPo::m_sampTypePtr, "samp_type_id");
}

}  // namespace qx
