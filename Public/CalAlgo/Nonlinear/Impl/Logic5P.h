#ifndef PUB_CALALGO_NONLINEAR_FACTORY_IMPL_LOGIC5P_H
#define PUB_CALALGO_NONLINEAR_FACTORY_IMPL_LOGIC5P_H

#include "CalAlgo/Abs/ACalAlgo.h"

/************************************************************
 *
 * R=R0 + K/(1+exp(-(a+b*log(C)+c*C)))
 *
 ************************************************************/
class Logic5P : public ACalAlgo {
 public:
  // Logic5P();
  //~Logic5P();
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
  void setKabcR0(double k, double a, double b, double c, double r0);

  double K() const;
  double A() const;
  double B() const;
  double C() const;
  double R0() const;
};

#endif  // PUB_CALALGO_NONLINEAR_FACTORY_IMPL_LOGIC5P_H
