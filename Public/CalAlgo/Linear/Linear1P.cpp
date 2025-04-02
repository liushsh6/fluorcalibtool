#include "Linear1P.h"

#include "CalAlgo/Detail/CalDetail.h"
#include "Utils/MacrosLog.h"

/************************************************************
 * 继承自 ICalAlgo 的方法
 ************************************************************/
/** @brief: 定标计算 **/
bool Linear1P::init(const std::vector<ICalAlgo::RCPair>& calibVect) {
  if (calibVect.size() < CalDetail::pointSize(calMethod())) {
    LOG_INFO << "calbration data size less than 1";
    return false;
  }
  std::pair<double, double> rcData = calibVect.front();

  double R = rcData.first;
  double C = rcData.second;

  if (isZero(R)) {
    LOG_INFO << "1P Linear failed";
    m_inited = false;
    return false;
  }
  double k = C / R;
  setK(k);
  m_inited = true;
  return true;
}

/** @brief:	由 浓度 计算 反应度 **/
bool Linear1P::calcR(double C, double& R) const {
  if (!isInited()) {
    return false;
  }
  double k = K();
  if (isZero(k)) {
    return false;
  }
  R = C / k;
  return true;
}

/** @brief:	由 反应度 计算 浓度 **/
bool Linear1P::calcC(double R, double& C, double, double) const {
  if (!isInited()) {
    return false;
  }
  C = K() * R;
  return true;
}

/** @brief:	获取定标类型 **/
ECalibrateMethod Linear1P::calMethod() const {
  return ECalibrateMethod::OnePointLinear;
}

void Linear1P::setK(double k) {
  m_paramVect.clear();
  m_paramVect.emplace_back(k);
}

double Linear1P::K() const { return param(0); }
