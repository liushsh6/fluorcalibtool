#ifndef ITEMPO_H
#define ITEMPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemGroupPo.h"

class RangePo;
class CalibDataPo;

typedef QSharedPointer<CalibDataPo> CalibDataPtr;
typedef QVector<CalibDataPtr> CalibDataPtrVect;

typedef QSharedPointer<RangePo> RangePtr;
typedef QVector<RangePtr> RangePtrVect;

class APP_DLL_EXPORT ItemPo : public APo {
  QX_PERSISTABLE_HPP(ItemPo)

 public:
  //计算类型
  enum CalculateType {
    CT_X1,
    CT_X2,
    CT_X1X2,
    CT_X2X1,
    CT_X3,
    CT_X1X3,
    CT_X2X3,
    CT_X3X1,
    CT_X3X2
  };

  // 定标类型
  enum CalibrationMethon {
    FactorMethod = 0,    // 因数法
    OnePointLinear = 1,  // 1点线性法
    TwoPointLinear = 2,  // 2点线性法
    FivePointLogic = 3,  // 5点非线性逻辑法

    FourPointLogic = 4,  // 4点非线性逻辑法
    FivePointExp = 5,    // 5点非线性指数法
    FivePointPoly = 6,   // 5点非线性多项式法
    Unknown = -1,
  };

 public:
  QString m_name;           /** 项目名称 **/
  QString m_unit;           /** 单位 **/
  quint8 m_decimal;         /** 小数位数 **/
  CalculateType m_calcType; /** 幅值计算类型 **/

  // SampleType m_sampleType;         /** 样本类型 **/
  CalibrationMethon m_calibMethon; /** 定标方法 **/

  double m_lineMin; /** 线性最小值 **/
  double m_lineMax; /** 线性最大值 **/

  ItemGroupPtr m_itemGroupPtr; /** 所属项目组 **/

  RangePtrVect m_rangePtrVect;         /** 范围标准 1->n **/
  CalibDataPtrVect m_calibDataPtrVect; /** 定标数据 1->n **/
};

typedef QSharedPointer<ItemPo> ItemPtr;

QX_REGISTER_HPP_PO(ItemPo, APo, 0)

#endif  // ITEMPO_H
