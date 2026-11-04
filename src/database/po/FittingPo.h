#ifndef FITTINGPO_H
#define FITTINGPO_H

#include "../base/APo.h"
#include "../calibfit/iface/FittingEnumDef.hpp"
#include "../calibfit/iface/PcModelAdapter.hpp"
#include "ItemPo.h"

#include <memory>
#include <vector>

class FittPointPo;
typedef QSharedPointer<FittPointPo> FittPointPtr;
typedef QVector<FittPointPtr> FittPointPtrVect;

class APP_DLL_EXPORT FittingPo : public APo {
  QX_PERSISTABLE_HPP(FittingPo)

public:
  ~FittingPo() { LOG_DEBUG << "~FittingPo()"; }

public:
  calibfit::FittingAlgo m_calibMethod = calibfit::FittingAlgo::Linear; /** 定标方法 **/

  float m_lineMin = 0;   /** 线性最小值 **/
  float m_lineMax = 100; /** 线性最大值 **/

  QByteArray m_calibPara;              /** 定标参数 **/
  FittPointPtrVect m_fittingPointVect; /** {浓度,反应度}列表 **/

  QString m_name;            /** 独立曲线名称 **/
  ItemPtr m_itemPtr;        /** 所属试剂条 **/

public:
  void setCalibData(const std::vector<double> &xVect,
                    const std::vector<double> &yVect);
  void getCalibData(std::vector<double> &xVect, std::vector<double> &yVect);

  bool fromCalibModel(const calibfit::PcModelAdapter &adapter);
  std::shared_ptr<calibfit::PcModelAdapter> toCalibModel() const;
};

QX_REGISTER_HPP_PO(FittingPo, APo, 0)

typedef QSharedPointer<FittingPo> FittingPtr;

#endif // FITTINGPO_H
