#ifndef SUBITEMPO_H
#define SUBITEMPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemPo.h"

class RangePo;
class SampPo;

typedef QSharedPointer<RangePo> RangePtr;
typedef QVector<RangePtr> RangePtrVect;

typedef QSharedPointer<SampPo> SampPtr;
typedef QVector<SampPtr> SampPtrVect;

class APP_DLL_EXPORT SubItemPo : public APo {
  QX_PERSISTABLE_HPP(SubItemPo)

 public:
  ItemType m_itemType; /** 项目类型 **/

  QString m_name;           /** 项目名称 **/
  QString m_unit;           /** 单位 **/
  quint32 m_decimal;        /** 小数位数 **/
  CalculateType m_calcType; /** 幅值计算类型 **/

  double m_lineMin; /** 线性最小值 **/
  double m_lineMax; /** 线性最大值 **/

  // bool m_isDelete;

  ItemPtr m_ItemPtr; /** 所属项目组 **/
  RangePtrVect m_rangePtrVect; /** 范围标准 1->n **/
  SampPtrVect m_sampPtrVect;   /** 样本数据 1->n **/
};

QX_REGISTER_HPP_PO(SubItemPo, APo, 0)

typedef QSharedPointer<SubItemPo> SubItemPoPtr;

#endif  // SUBITEMPO_H
