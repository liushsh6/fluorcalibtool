#ifndef FITTINGPO_H
#define FITTINGPO_H

#include "../Base/APo.h"
#include "Database/calibfit/iface/FitModel.hpp"
#include "Database/calibfit/iface/FittingEnumDef.hpp"
#include "SampTypePo.h"
#include "SubItemPo.h"

#include <vector>

class FittPointPo;
typedef QSharedPointer<FittPointPo> FittPointPtr;
typedef QVector<FittPointPtr> FittPointPtrVect;

class APP_DLL_EXPORT FittingPo : public APo {
  QX_PERSISTABLE_HPP(FittingPo)

public:
  ~FittingPo() { LOG_DEBUG << "~FittingPo()"; }

public:
  calibfit::FittingAlgo m_calibMethon; /** 定标方法 **/

  double m_deviationR;                 /** 偏差R **/
  QByteArray m_calibPara;              /** 定标参数 **/
  FittPointPtrVect m_fittingPointVect; /** {浓度,反应度}列表 **/

  SubItemPtr m_subItemPtr;   /** 对应的项目 **/
  SampTypePtr m_sampTypePtr; /** 对应的样本 **/

public:
  void setCalibData(const std::vector<double> &xVect,
                    const std::vector<double> &yVect);
  void getCalibData(std::vector<double> &xVect, std::vector<double> &yVect);

  bool saveModelParams(const calibfit::FitModel &model);
  FitModelPtr loadModelParams() const;
  std::string modelDebugString() const;

  bool saveModelHolder(const calibfit::ModelHolder &holder);
  bool loadModelHolder(calibfit::ModelHolder &holder) const;
};

QX_REGISTER_HPP_PO(FittingPo, APo, 0)

typedef QSharedPointer<FittingPo> FittingPtr;

#endif // FITTINGPO_H
