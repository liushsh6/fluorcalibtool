#ifndef PUB_CALALGO_LINEAR_LINEAR2P_H
#define PUB_CALALGO_LINEAR_LINEAR2P_H

#include "CalAlgo/Abs/ACalAlgo.h"

/************************************************************
 *
 * C=R*K+b
 *
 ************************************************************/
class Linear2P : public ACalAlgo {
 public:
  /************************************************************
   * 继承自 ICalAlgo 的方法
   ************************************************************/

  /** @brief: 定标计算 **/
  virtual bool init(const std::vector<RCPair>& calibVect) override;

  /** @brief:	由 浓度 计算 反应度 **/
  virtual bool calcR(double C, double& R) const override;

  /** @brief:	由 反应度 计算 浓度 **/
  virtual bool calcC(double R, double& C, double min = sg_lineRangeMin,
                     double max = sg_lineRangeMax) const override;

  /** @brief:	获取定标类型 **/
  virtual ECalibrateMethod calMethod() const override;

 private:
  void setKB(double k, double b);

  double K() const;
  double B() const;
};

#endif  // PUB_CALALGO_LINEAR_LINEAR2P_H
