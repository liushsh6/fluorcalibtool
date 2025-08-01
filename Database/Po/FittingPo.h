#ifndef FITTINGPO_H
#define FITTINGPO_H

#include "../Base/APo.h"
#include "Algorithm/Fitting/Interface/FittingEnumDef.h"
#include "SampTypePo.h"
#include "SubItemPo.h"

class APP_DLL_EXPORT FittingPo : public APo {
  QX_PERSISTABLE_HPP(FittingPo)

 public:
  calib::FiitingAlgo m_calibMethon; /** 定标方法 **/

  QByteArray m_calibPara; /** 定标参数 **/
  QByteArray m_calibData; /** {浓度,反应度}列表 **/

  SubItemPtr m_subItemPtr;   /** 对应的项目 **/
  SampTypePtr m_sampTypePtr; /** 对应的样本 **/

 public:
  void setCalibData(const QVector<double> &xVect, const QVector<double> &yVect);
  void getCalibData(QVector<double> &xVect, QVector<double> &yVect);
};

QX_REGISTER_HPP_PO(FittingPo, APo, 0)

typedef QSharedPointer<FittingPo> SampPtr;

#endif  // FITTINGPO_H
