#pragma once
#include "database/calibfit/fluor/PoDef.h"
#include <QxOrm.h>
struct SampTypePo {
  qint64 id = 0;                                    /** 主键 **/
  qint64 itemId = 0;                                /** 所属试剂 **/
  qint64 sampleType = qint64(SampType::WholeBlood); /** 样本类别 **/
  SampTypePo() = default;
  SampTypePo(qint64 identity, SampType kind = SampType::WholeBlood)
      : id(identity), sampleType(qint64(kind)) {}
};
QX_REGISTER_PRIMARY_KEY(SampTypePo, qint64)
QX_REGISTER_HPP(SampTypePo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, SampTypePo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, SampTypePo)
