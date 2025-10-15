#include "FittingPo.h"

#include <QxOrm_Impl.h>

#include "../Base/precompiled.h"
#include "FittPointPo.h"

QX_REGISTER_CPP_PO(FittingPo)
QX_PERSISTABLE_CPP(FittingPo)

namespace qx {

template <>
void register_class(QxClass<FittingPo> &t) {
  t.setName("d_fitting");

  // t.data(&FittingPo::m_sampIndex, "samp_index");
  t.data(&FittingPo::m_calibMethon, "calib_methon");

  t.data(&FittingPo::m_calibPara, "calib_para");
  t.relationOneToMany(&FittingPo::m_fittingPointVect, "list_fitting_point",
                      "fitting_id");

  // TODO:删除此参数
  t.data(&FittingPo::m_calibData, "calib_data");

  t.relationManyToOne(&FittingPo::m_subItemPtr, "sub_item_id");
  t.relationManyToOne(&FittingPo::m_sampTypePtr, "samp_type_id");
}

}  // namespace qx

void FittingPo::setCalibData(const std::vector<double> &xVect,
                             const std::vector<double> &yVect) {
  QByteArray buf;
  QDataStream stream(&buf, QIODevice::WriteOnly);
  stream.setVersion(QDataStream::Qt_4_8);
  stream << xVect << yVect;
  this->m_calibData = buf;
}

void FittingPo::getCalibData(std::vector<double> &xVect,
                             std::vector<double> &yVect) {
  QByteArray buf = this->m_calibData;
  QDataStream stream(&buf, QIODevice::ReadOnly);
  stream.setVersion(QDataStream::Qt_4_8);
  stream >> xVect >> yVect;
}
