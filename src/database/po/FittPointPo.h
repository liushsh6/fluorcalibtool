#pragma once
#include <QxOrm.h>
struct FittPointPo {
  qint64 id = 0;            /** 主键 **/
  qint64 curveId = 0;       /** 所属拟合曲线 **/
  double concentration = 0; /** 浓度 **/
  double response = 0;      /** 反应度 **/
  FittPointPo() = default;
  FittPointPo(double x, double y) : concentration(x), response(y) {}
};
QX_REGISTER_PRIMARY_KEY(FittPointPo, qint64)
QX_REGISTER_HPP(FittPointPo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, FittPointPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, FittPointPo)
