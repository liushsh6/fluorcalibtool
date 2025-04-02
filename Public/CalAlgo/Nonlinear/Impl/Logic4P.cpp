#include "Logic4P.h"

#include "CalAlgo/Alg/Scale.h"
#include "CalAlgo/Detail/CalDetail.h"
#include "Utils/MacrosLog.h"

/************************************************************
 * 继承自 ICalAlgo 的方法
 ************************************************************/
/** @brief: 定标计算 **/
bool Logic4P::init(const std::vector<RCPair> &calibVect) {
  if (calibVect.size() < CalDetail::pointSize(calMethod())) {
    LOG_INFO << "calbration data size less than"
             << CalDetail::pointSize(calMethod());
    return false;
  }

  size_t n = 4;  // 数据点数量
  double para_data[] = {0.0, 0.0, 0.0, 0.0};
  double x_data[] = {calibVect.at(0).second, calibVect.at(1).second,
                     calibVect.at(2).second, calibVect.at(3).second};
  double y_data[] = {calibVect.at(0).first, calibVect.at(1).first,
                     calibVect.at(2).first, calibVect.at(3).first};

  if (!mainlinefit4p(para_data, x_data, y_data, n)) {
    LOG_WARN << "logic four point failed!";
  }

  double K_result = para_data[0];
  double a_result = para_data[1];
  double b_result = para_data[2];
  double R0_result = para_data[3];

  setKabR0(K_result, a_result, b_result, R0_result);
  m_inited = true;
  return true;
}

/** @brief:	由 浓度 计算 反应度 **/
bool Logic4P::calcR(double CValue, double &R) const {
  if (!isInited()) {
    return false;
  }

  double paramArr[]{K(), A(), B(), R0()};
  R = log4p(paramArr, 4, CValue);
  return true;
}

/** @brief:	由 反应度 计算 浓度 **/
bool Logic4P::calcC(double R, double &CValue, double min, double max) const {
  if (!isInited()) {
    return false;
  }
  /** K,a,b,c,R0 **/
  if (isZero(max - min)) {
    min = sg_lineRangeMin;
    max = sg_lineRangeMax;
  } else {
    max = std::max(min, max) * sg_lineMaxRate;
    min = 0.0f;
  }
  double para_data[]{K(), A(), B(), R0()};
  return calcons_log4p_WithLinit(para_data, &CValue, R, min, max);
}

/** @brief:	获取定标类型 **/
ECalibrateMethod Logic4P::calMethod() const {
  return ECalibrateMethod::FourPointLogic;
}

void Logic4P::setKabR0(double k, double a, double b, double r0) {
  m_paramVect.clear();
  m_paramVect.emplace_back(k);
  m_paramVect.emplace_back(a);
  m_paramVect.emplace_back(b);
  m_paramVect.emplace_back(r0);
}

double Logic4P::K() const { return param(0); }
double Logic4P::A() const { return param(1); }
double Logic4P::B() const { return param(2); }
double Logic4P::R0() const { return param(3); }
