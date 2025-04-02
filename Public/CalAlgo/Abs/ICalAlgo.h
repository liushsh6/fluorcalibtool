#ifndef PUB_CALALGO_ABS_ICALALGO_H
#define PUB_CALALGO_ABS_ICALALGO_H

#include <QString>
#include <vector>

#include "Common/GlobalEnum.h"

/************************************************************
 * 定标功能
 * R: 反应度
 * C: 浓度
 ************************************************************/
class ICalAlgo {
 public:
  /** @brief: <反应度, 浓度> R:反应度，C:浓度 **/
  using RCPair = std::pair<double, double>;
  /** @brief	: 浮点数为零时的判断标准 **/
  constexpr static double sg_zero = 0.0000001;

  /** @brief	: 默认线性范围区间 **/
  constexpr static double sg_lineRangeMin = 0.0;
  constexpr static double sg_lineRangeMax = 1000.0;

  /** @brief	: 线性范围最大值的倍率 **/
  constexpr static double sg_lineMaxRate = 1.5;

  virtual ~ICalAlgo() = default;

  /** @brief:	定标记录初始化：间接初始化 **/
  virtual bool init(const std::vector<RCPair>& calibVect) = 0;

  /** @brief:	定标参数初始化：直接初始化 **/
  virtual bool init(const std::vector<double>& paramVect) = 0;

  /** @brief:	设置定标参数向量 **/
  virtual bool isInited() const = 0;

  /** @brief:	获取定标参数向量 **/
  virtual const std::vector<double>& paramVect() const = 0;

  /** @brief:	由 浓度 计算 反应度 **/
  virtual bool calcR(double C, double& R) const = 0;

  /** @brief:	由 反应度 计算 浓度 **/
  //  virtual bool calcC(double R, double& C, double min = sg_lineRangeMin,
  //                     double max = sg_lineRangeMax) const = 0;
  virtual bool calcC(double R, double& C, double min, double max) const = 0;

  /** @brief:	获取定标类型 **/
  virtual ECalibrateMethod calMethod() const = 0;
};

#endif  // PUB_CALALGO_ABS_ICALALGO_H
