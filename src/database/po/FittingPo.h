#pragma once
#include "FittPointPo.h"
#include "database/calibfit/core/Coefficients.hpp"
#include "database/calibfit/core/Domain.hpp"
#include "database/calibfit/iface/FittingEnumDef.hpp"
#include <QByteArray>
#include <QString>
#include <QVector>
#include <QxOrm.h>
#include <optional>
// 拟合曲线
struct FittingPo {
  qint64 id = 0;                                         /** 主键 **/
  qint64 itemId = 0;                                     /** 所属试剂 **/
  QString name;                                          /** 独立曲线名称 **/
  qint64 method = qint64(calibfit::FittingAlgo::Linear); /** 定标方法 **/
  double lineMin = 0;                                    /** 线性最小值 **/
  double lineMax = 100;                                  /** 线性最大值 **/
  std::optional<calibfit::Coefficients> coefficients;    /** 拟合系数 **/
  QVector<double> breakpoints;                           /** 分段断点 **/
  int degree = 2;                                        /** 多项式次数 **/
  QVector<FittPointPo> points;                           /** 定标点列表 **/
  QByteArray coefficientBlob; /** 拟合系数存储数据 **/
  QByteArray breakpointsBlob; /** 分段断点存储数据 **/
  calibfit::Domain domain() const { return {lineMin, lineMax}; }
};
QX_REGISTER_PRIMARY_KEY(FittingPo, qint64)
QX_REGISTER_HPP(FittingPo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, FittingPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, FittingPo)
