#ifndef PUB_CALALGO_NONLINEAR_FACTORY_IMPL_POLY5P_H
#define PUB_CALALGO_NONLINEAR_FACTORY_IMPL_POLY5P_H

#include "CalAlgo/Abs/ACalAlgo.h"

class Poly5P : public ACalAlgo {
 public:
  /************************************************************
   * 继承自 ICalAlgo 的方法
   ************************************************************/
  /** @brief: 定标计算 **/
  virtual bool init(const std::vector<RCPair> &calibVect) override;

  /** @brief:	由 浓度 计算 反应度 **/
  virtual bool calcR(double C, double &R) const override;

  /** @brief:	由 反应度 计算 浓度 **/
  virtual bool calcC(double R, double &C, double min = sg_lineRangeMin,
                     double max = sg_lineRangeMax) const override;

  /** @brief:	获取定标类型 **/
  virtual ECalibrateMethod calMethod() const override;

 private:
  void setDcbaR0(double d, double c, double b, double a, double r0);

  double D() const;
  double C() const;
  double B() const;
  double A() const;
  double R0() const;
};

#endif  // #define PUB_CALALGO_NONLINEAR_FACTORY_IMPL_POLY5P_H
