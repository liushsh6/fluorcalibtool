#include "Linear2P.h"

#include "CalAlgo/Detail/CalDetail.h"
#include "Utils/MacrosLog.h"

/** @brief: 定标计算 **/
bool Linear2P::init(const std::vector<ICalAlgo::RCPair>& calibVect) {
  if (calibVect.size() < CalDetail::pointSize(calMethod())) {
    LOG_INFO << "calbration data size less than 1";
    return false;
  }
  std::pair<double, double> rcData1 = calibVect.front();
  std::pair<double, double> rcData2 =
      calibVect.at(CalDetail::pointSize(calMethod()) - 1);

  double rDiff = rcData2.first - rcData1.first;
  if (isZero(rDiff)) {
    LOG_INFO << "2P Linear failed";
    m_inited = false;
    return false;
  }

  double K = (rcData2.second - rcData1.second) / rDiff;
  double b = rcData1.second - (K * rcData1.first);
  setKB(K, b);
  m_inited = true;
  return true;
}

/** @brief:	由 浓度 计算 反应度 **/
bool Linear2P::calcR(double C, double& R) const {
  if (!isInited()) {
    return false;
  }
  // R = (C - b) / K
  double k = K();
  if (isZero(k)) {
    return false;
  }
  double b = B();
  R = (C - b) / k;
  return true;
}

/** @brief:	由 反应度 计算 浓度 **/
bool Linear2P::calcC(double R, double& C, double, double) const {
  if (!isInited()) {
    return false;
  }
  // C = R * K + b
  double k = K();
  double b = B();
  C = R * k + b;
  return true;
}

ECalibrateMethod Linear2P::calMethod() const {
  return ECalibrateMethod::TwoPointLinear;
}

void Linear2P::setKB(double k, double b) {
  m_paramVect.clear();
  m_paramVect.emplace_back(k);
  m_paramVect.emplace_back(b);
}

double Linear2P::K() const { return param(0); }

double Linear2P::B() const { return param(1); }
