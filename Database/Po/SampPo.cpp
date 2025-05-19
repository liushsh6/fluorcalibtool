#include "SampPo.h"

#include <QxOrm_Impl.h>

#include "Database/Base/precompiled.h"
#include "Database/Po/CalibDataPo.h"

QX_REGISTER_CPP_PO(SampPo)
QX_PERSISTABLE_CPP(SampPo)

namespace qx {

template <>
void register_class(QxClass<SampPo> &t) {
  t.setName("d_samp");

  // t.data(&SampPo::m_sampIndex, "samp_index");
  t.data(&SampPo::m_calibMethon, "calib_methon");
  t.data(&SampPo::m_calParam, "cal_param");

  t.data(&SampPo::m_calibDataBlob, "calib_data_blob");

  t.relationManyToOne(&SampPo::m_itemPtr, "item_id");
  t.relationManyToOne(&SampPo::m_sampTypePtr, "samp_type_id");
  // t.relationOneToMany(&SampPo::m_calibDataPtrVect, "list_calib_data",
  //                     "samp_id");

  // m_calibDataPtrVect
}

}  // namespace qx

void SampPo::setCalibData(const QVector<double> &slobVect,
                          const QVector<double> &reacVect) {
  QByteArray buf;
  QDataStream stream(&buf, QIODevice::WriteOnly);
  stream.setVersion(QDataStream::Qt_4_8);
  stream << slobVect << reacVect;
  this->m_calibDataBlob = buf;
}

void SampPo::getCalibData(QVector<double> &slobVect,
                          QVector<double> &reacVect) {
  QByteArray buf = this->m_calibDataBlob;
  QDataStream stream(&buf, QIODevice::ReadOnly);
  stream.setVersion(QDataStream::Qt_4_8);
  stream >> slobVect >> reacVect;
}
