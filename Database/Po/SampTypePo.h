#ifndef SAMPTYPEPO_H
#define SAMPTYPEPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemGroupPo.h"

class SampPo;
typedef QSharedPointer<SampPo> SampPtr;
typedef QVector<SampPtr> SampPtrVect;

class APP_DLL_EXPORT SampTypePo : public APo {
  QX_PERSISTABLE_HPP(SampTypePo)
 public:
 public:
  // int m_sampIndex;     /** 样本索引 **/
  SampType m_sampType; /** 样本类别 **/

  bool m_isDelete;

  ItemGroupPtr m_itemGroupPtr; /** 所属项目组 **/
  SampPtrVect m_sampPtrVect;   /** 样本实例 1->n **/
};

QX_REGISTER_HPP_PO(SampTypePo, APo, 0)

typedef QSharedPointer<SampTypePo> SampTypePtr;

QString enumToUiString(SampType t);

#endif  // SAMPTYPEPO_H
