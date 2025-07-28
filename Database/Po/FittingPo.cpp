#include "FittingPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"

QX_REGISTER_CPP_PO(FittingPo)
QX_PERSISTABLE_CPP(FittingPo)

namespace qx {

template <>
void register_class(QxClass<FittingPo> &t) {
  t.setName("d_fitting");

  // t.data(&FittingPo::m_sampIndex, "samp_index");
  t.data(&FittingPo::m_calibMethon, "calib_methon");

  t.data(&FittingPo::m_calibPara, "calib_para");
  t.data(&FittingPo::m_calibData, "calib_data");

  t.relationManyToOne(&FittingPo::m_subItemPtr, "sub_item_id");
  t.relationManyToOne(&FittingPo::m_sampTypePtr, "samp_type_id");
}

}  // namespace qx
