#ifndef FITTINGPO_H
#define FITTINGPO_H

#include <QObject>

#include "../Base/APo.h"
#include "Algorithm/Fitting/Interface/FittingEnumDef.h"
#include "SampTypePo.h"
#include "SubItemPo.h"

class APP_DLL_EXPORT FittingPo : public APo {
  QX_PERSISTABLE_HPP(FittingPo)

 public:
  calib::FiitingAlgo m_calibMethon; /** 定标方法 **/
  /** @brief: 定标参数，多个double组成的blob **/
  QByteArray m_calParam;      /** 定标参数 **/
  QByteArray m_calibDataBlob; /** {浓度,反应度}列表 **/

  SubItemPtr m_itemPtr;      /** 对应的项目 **/
  SampTypePtr m_sampTypePtr; /** 对应的样本 **/

  // CalibDataPtrVect m_calibDataPtrVect; /** 定标数据 1->n **/
};

QX_REGISTER_HPP_PO(FittingPo, APo, 0)

typedef QSharedPointer<FittingPo> SampPtr;

#endif  // FITTINGPO_H
