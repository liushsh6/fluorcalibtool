#pragma once
#include "database/calibfit/fluor/PoDef.h"
#include <QxOrm.h>
struct PeakPo {
  qint64 id = 0;                            /** 主键 **/
  qint64 itemId = 0;                        /** 所属试剂 **/
  qint64 peakType = qint64(PeakType::PT_C); /** 峰值类型 **/
  int startPos = 0;                         /** 起始位 **/
  int endPos = 100;                         /** 结束位 **/
  int number = 10;                          /** 取值数量 **/
  PeakPo() = default;
  PeakPo(PeakType type, int start, int end, int count)
      : peakType(qint64(type)), startPos(start), endPos(end), number(count) {}
};
QX_REGISTER_PRIMARY_KEY(PeakPo, qint64)
QX_REGISTER_HPP(PeakPo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, PeakPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, PeakPo)
