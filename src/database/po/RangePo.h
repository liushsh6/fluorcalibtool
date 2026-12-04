#pragma once
#include <QString>
#include <QxOrm.h>
#include <utility>
struct RangePo {
  qint64 id = 0;         /** 主键 **/
  qint64 profileId = 0;  /** 所属参考范围配置 **/
  double minValue = 0;   /** 最小值 **/
  double maxValue = 100; /** 最大值 **/
  QString label;         /** 结论（保留原字段名） **/
  bool isNormal = true;  /** 是否为正常参考区间 **/
  QString tag;           /** 标签 **/
  RangePo() = default;
  RangePo(double minimum, double maximum, QString text = {}, bool normal = true,
          QString tagText = {})
      : minValue(minimum), maxValue(maximum), label(std::move(text)),
        isNormal(normal), tag(std::move(tagText)) {}
};
QX_REGISTER_PRIMARY_KEY(RangePo, qint64)
QX_REGISTER_HPP(RangePo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, RangePo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, RangePo)
