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
    CT_C = 0,

    CT_T1,
    CT_C_T1,
    CT_T1_C,

    CT_T2,
    CT_C_T2,
    CT_T2_C,
    CT_T1_T2,
    CT_T2_T1,

    CT_T3,
    CT_C_T3,
    CT_T3_C,
    CT_T1_T3,
    CT_T3_T1,
    CT_T2_T3,
    CT_T3_T2,
  };

 public:
  ItemType m_itemType; /** 项目类型 **/

  QString m_name;           /** 项目名称 **/
  QString m_unit;           /** 单位 **/
  quint32 m_decimal;        /** 小数位数 **/
  CalculateType m_calcType; /** 幅值计算类型 **/

  double m_lineMin; /** 线性最小值 **/
  double m_lineMax; /** 线性最大值 **/

  /** @brief: 定标参数，多个double组成的blob **/
  QByteArray m_calParam;

  // /* 定标参数，严格遵守顺序 */
  // double m_k = 1;   // K
  // double m_a = 0;   // a
  // double m_b = 0;   // b
  // double m_c = 0;   // c
  // double m_r0 = 0;  // B/R0

  bool m_isDelete;

  ItemGroupPtr m_itemGroupPtr; /** 所属项目组 **/

  RangePtrVect m_rangePtrVect;         /** 范围标准 1->n **/
  CalibDataPtrVect m_calibDataPtrVect; /** 定标数据 1->n **/
};

typedef QSharedPointer<ItemPo> ItemPtr;

QX_REGISTER_HPP_PO(ItemPo, APo, 0)

#endif  // ITEMPO_H
