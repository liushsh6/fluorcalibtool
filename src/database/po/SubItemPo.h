#pragma once
#include "database/calibfit/fluor/PoDef.h"
#include <QString>
#include <QxOrm.h>
#include <utility>

// 检测子项目
struct SubItemPo {
  qint64 id = 0;                                      /** 主键 **/
  qint64 itemId = 0;                                  /** 所属试剂 **/
  QString name = QStringLiteral("Item");              /** 项目名称 **/
  QString unit;                                       /** 单位 **/
  int decimal = 2;                                    /** 小数位数 **/
  bool hideConcentration = false;                     /** 隐藏浓度数值 **/
  qint64 p1 = qint64(PeakType::PT_C);                 /** P1 映射关系 **/
  qint64 p2 = qint64(PeakType::PT_T1);                /** P2 映射关系 **/
  qint64 p3 = qint64(PeakType::PT_T2);                /** P3 映射关系 **/
  qint64 formulaType = qint64(FormulaType::P1OverP2); /** 幅值计算公式 **/
  SubItemPo() = default;
  SubItemPo(qint64 identity, QString n = QStringLiteral("Item"), QString u = {},
            int decimals = 2, bool hide = false, PeakType a = PeakType::PT_C,
            PeakType b = PeakType::PT_T1, PeakType c = PeakType::PT_T2,
            FormulaType f = FormulaType::P1OverP2)
      : id(identity), name(std::move(n)), unit(std::move(u)), decimal(decimals),
        hideConcentration(hide), p1(qint64(a)), p2(qint64(b)), p3(qint64(c)),
        formulaType(qint64(f)) {}
};
QX_REGISTER_PRIMARY_KEY(SubItemPo, qint64)
QX_REGISTER_HPP(SubItemPo, qx::trait::no_base_class_defined, 0)
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, SubItemPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, SubItemPo)
