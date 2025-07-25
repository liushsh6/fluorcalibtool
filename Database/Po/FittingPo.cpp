#include "FittingPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"

QX_REGISTER_CPP_PO(FittingPo)
QX_PERSISTABLE_CPP(FittingPo)

namespace qx {

template <>
void register_class(QxClass<FittingPo> &t) {
  t.setName("d_samp");

  // t.data(&FittingPo::m_sampIndex, "samp_index");
  t.data(&FittingPo::m_calibMethon, "calib_methon");
  t.data(&FittingPo::m_calParam, "cal_param");

  t.data(&FittingPo::m_calibDataBlob, "calib_data_blob");

  t.relationManyToOne(&FittingPo::m_itemPtr, "item_id");
  t.relationManyToOne(&FittingPo::m_sampTypePtr, "samp_type_id");
  // t.relationOneToMany(&FittingPo::m_calibDataPtrVect, "list_calib_data",
  //                     "samp_id");

  // m_calibDataPtrVect
}

}  // namespace qx
