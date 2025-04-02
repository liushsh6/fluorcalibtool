#include "Logic5P.h"

#include <cmath>
#include <iostream>

#include "CalAlgo/Alg/Scale.h"
#include "CalAlgo/Detail/CalDetail.h"
#include "Utils/MacrosLog.h"

// Logic5P::Logic5P() : ACalAlgo() {
//  LOG_INFO << "LogicFiveP construction:" << this;
//}
//
// Logic5P::~Logic5P() { LOG_INFO << "LogicFiveP destruction:" << this; }

/** @brief: 定标计算 **/
bool Logic5P::init(const std::vector<RCPair> &dataVect) {
  if (dataVect.size() < CalDetail::pointSize(calMethod())) {
    LOG_INFO << "calbration data size less than"
             << CalDetail::pointSize(calMethod());
    return false;
  }

  size_t n = 5;  // 数据点数量
  double para_data[] = {0.0, 0.0, 0.0, 0.0, 0.0};
  double x_data[] = {dataVect.at(0).second, dataVect.at(1).second,
                     dataVect.at(2).second, dataVect.at(3).second,
                     dataVect.at(4).second};
  double y_data[] = {dataVect.at(0).first, dataVect.at(1).first,
                     dataVect.at(2).first, dataVect.at(3).first,
                     dataVect.at(4).first};

  if (!mainlinefit5p(para_data, x_data, y_data, n)) {
    LOG_WARN << "logic five point failed!";
  }

  double K_result = para_data[0];
  double a_result = para_data[1];
  double b_result = para_data[2];
  double c_result = para_data[3];
  double R0_result = para_data[4];

  setKabcR0(K_result, a_result, b_result, c_result, R0_result);
  m_inited = true;
  return true;
}

/** @brief:	由 浓度 计算 反应度 **/
bool Logic5P::calcR(double CValue, double &R) const {
  if (!isInited()) {
    return false;
  }

  double paramArr[]{K(), A(), B(), C(), R0()};
  R = log5p(paramArr, 5, CValue);
  return true;
}

/** @brief:	由 反应度 计算 浓度 **/
bool Logic5P::calcC(double R, double &CValue, double min, double max) const {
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
  double para_data[]{K(), A(), B(), C(), R0()};
  return calcons_log5p_WithLinit(para_data, &CValue, R, min, max);
}

/** @brief:	获取定标类型 **/
ECalibrateMethod Logic5P::calMethod() const {
  return ECalibrateMethod::FivePointLogic;
}

void Logic5P::setKabcR0(double k, double a, double b, double c, double r0) {
  m_paramVect.clear();
  m_paramVect.emplace_back(k);
  m_paramVect.emplace_back(a);
  m_paramVect.emplace_back(b);
  m_paramVect.emplace_back(c);
  m_paramVect.emplace_back(r0);
}

double Logic5P::K() const { return param(0); }
double Logic5P::A() const { return param(1); }
double Logic5P::B() const { return param(2); }
double Logic5P::C() const { return param(3); }
double Logic5P::R0() const { return param(4); }
