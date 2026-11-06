#pragma once
#include <QByteArray>
#include <QxOrm.h>
#include <utility>
struct RawDataPo {
  qint64 id = 0;           /** 主键 **/
  qint64 itemId = 0;       /** 所属试剂 **/
  qint64 sampleTypeId = 0; /** 样本类型 **/
  int solutionIndex = 0;   /** 溶液序号 **/
  QByteArray newPayload;   /** 待保存的原始波形 **/
  RawDataPo() = default;
  RawDataPo(qint64 identity, qint64 sample, int solution, QByteArray wave = {})
      : id(identity), sampleTypeId(sample), solutionIndex(solution),
        newPayload(std::move(wave)) {}
};
QX_REGISTER_PRIMARY_KEY(RawDataPo, qint64)
QX_REGISTER_HPP(RawDataPo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, RawDataPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, RawDataPo)
