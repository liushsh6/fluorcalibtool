#ifndef PUB_CALALGO_NONLINEAR_AGENT_NONLINEARAGENT_H
#define PUB_CALALGO_NONLINEAR_AGENT_NONLINEARAGENT_H

#include "CalAlgo/Abs/ACalAlgo.h"
#include "Common/GlobalEnum.h"
#include "Utils/Singleton.h"

class NonlinearAgentData;

class NonlinearAgent : public ACalAlgo {
 public:
  NonlinearAgent();

  void setCalMethod(ECalibrateMethod calMethod);

  /** @brief:	定标记录初始化：间接初始化 **/
  virtual bool init(const std::vector<RCPair>& calibVect) override;

  /** @brief:	定标参数初始化：直接初始化 **/
  virtual bool init(const std::vector<double>& paramVect) override;

  /** @brief:	获取定标类型 **/
  ECalibrateMethod calMethod() const;

  /** @brief:	由 浓度 计算 反应度 **/
  bool calcR(double C, double& R) const;

  /** @brief:	由 反应度 计算 浓度 **/
  bool calcC(double R, double& C, double min = sg_lineRangeMin,
             double max = sg_lineRangeMax) const;

 protected:
  ECalibrateMethod m_calMethod;
  NonlinearAgentData* m_dataPtr;
};

#endif  // PUB_CALALGO_NONLINEAR_AGENT_NONLINEARAGENT_H
