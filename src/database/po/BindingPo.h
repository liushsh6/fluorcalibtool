#pragma once
#include <QxOrm.h>
// 项目与样本类型绑定
struct BindingPo {
  qint64 id = 0;                  /** 主键 **/
  qint64 itemId = 0;              /** 所属试剂 **/
  qint64 subItemId = 0;           /** 检测项目 **/
  qint64 sampleTypeId = 0;        /** 样本类型 **/
  qint64 curveId = 0;             /** 拟合曲线 **/
  qint64 rangeProfileId = 0;      /** 参考范围配置 **/
  double calibrationFactor = 1.0; /** 校准系数 **/
  BindingPo() = default;
  BindingPo(qint64 sub, qint64 sample, qint64 curve = 0, qint64 range = 0,
            double factor = 1.0)
      : subItemId(sub), sampleTypeId(sample), curveId(curve),
        rangeProfileId(range), calibrationFactor(factor) {}
  bool empty() const {
    return !curveId && !rangeProfileId && calibrationFactor == 1.0;
  }
};
QX_REGISTER_PRIMARY_KEY(BindingPo, qint64)
QX_REGISTER_HPP(BindingPo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, BindingPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, BindingPo)
