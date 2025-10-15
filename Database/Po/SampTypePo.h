#ifndef SAMPTYPEPO_H
#define SAMPTYPEPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemPo.h"

class FittingPo;
typedef QSharedPointer<FittingPo> FittingPtr;
typedef QVector<FittingPtr> FittingPtrVect;

class APP_DLL_EXPORT SampTypePo : public APo {
  QX_PERSISTABLE_HPP(SampTypePo)
 public:
  ~SampTypePo() { LOG_DEBUG << "~SampTypePo()"; }

 public:
  SampType m_sampType; /** 样本类别 **/

  ItemPtr m_itemPtr; /** 所属项目组 **/

  // TODO:删除关系
  FittingPtrVect m_fittingPtrVect; /** 样本实例 1->n **/
};

QX_REGISTER_HPP_PO(SampTypePo, APo, 0)

typedef QSharedPointer<SampTypePo> SampTypePtr;

QString enumToUiString(SampType t);

#endif  // SAMPTYPEPO_H
