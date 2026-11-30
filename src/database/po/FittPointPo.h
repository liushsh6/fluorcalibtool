#pragma once
#include <QVariant>
#include <QxOrm.h>
struct FittPointPo {
  qint64 id = 0;            /** 主键 **/
  qint64 curveId = 0;       /** 所属拟合曲线 **/
  QVariant concentration; /** 浓度，未填写为 SQL NULL **/
  QVariant response;      /** 反应度，未填写为 SQL NULL **/
  FittPointPo() = default;
  FittPointPo(double x, double y) : concentration(x), response(y) {}
  bool empty() const { return concentration.isNull() && response.isNull(); }
  bool complete() const { return !concentration.isNull() && !response.isNull(); }
};
QX_REGISTER_PRIMARY_KEY(FittPointPo, qint64)
QX_REGISTER_HPP(FittPointPo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, FittPointPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, FittPointPo)
