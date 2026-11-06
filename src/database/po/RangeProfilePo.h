#pragma once
#include "RangePo.h"
#include <QString>
#include <QVector>
#include <QxOrm.h>

// 共享参考范围配置
struct RangeProfilePo {
  qint64 id = 0;             /** 主键 **/
  qint64 itemId{};           /** 所属试剂 **/
  QString name{};            /** 参考范围配置名称 **/
  QVector<RangePo> ranges{}; /** 参考区间列表 **/
};

QX_REGISTER_PRIMARY_KEY(RangeProfilePo, qint64)
QX_REGISTER_HPP(RangeProfilePo, qx::trait::no_base_class_defined, 0)
// Declare the mapping before another translation unit instantiates QxClass.
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, RangeProfilePo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, RangeProfilePo)
