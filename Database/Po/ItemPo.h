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
  enum ItemType { IT_T1 = 0, IT_T2, IT_T3 };

  // 计算类型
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

 public:
  ItemType m_itemType; /** 项目类型 **/

  QString m_name;           /** 项目名称 **/
  QString m_unit;           /** 单位 **/
  quint32 m_decimal;        /** 小数位数 **/
  CalculateType m_calcType; /** 幅值计算类型 **/

  double m_lineMin; /** 线性最小值 **/
  double m_lineMax; /** 线性最大值 **/

  bool m_isDelete;

  ItemGroupPtr m_itemGroupPtr; /** 所属项目组 **/

  RangePtrVect m_rangePtrVect;         /** 范围标准 1->n **/
  CalibDataPtrVect m_calibDataPtrVect; /** 定标数据 1->n **/
};

typedef QSharedPointer<ItemPo> ItemPtr;

QX_REGISTER_HPP_PO(ItemPo, APo, 0)

#endif  // ITEMPO_H
