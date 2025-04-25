#include "ACalAlgo.h"

#include "CalAlgo/Detail/CalDetail.h"
#include "Utils/MacrosLog.h"

ACalAlgo::ACalAlgo() : m_inited{false} {
  LOG_DEBUG << "ACalAlgo construction:" << this;
}
ACalAlgo::~ACalAlgo() { LOG_DEBUG << "ACalAlgo destruction:" << this; }

bool ACalAlgo::isZero(double value) {
  return (value < sg_zero) && (value > -sg_zero);
}

/** @brief:	设置定标参数向量 **/
bool ACalAlgo::init(const std::vector<double>& paramVect) {
  if (paramVect.size() < CalDetail::paramSize(calMethod())) {
    m_inited = false;
    return false;
  }
  m_paramVect = paramVect;
  m_inited = true;
  return true;
}

/** @brief:	设置定标参数向量 **/
bool ACalAlgo::isInited() const { return m_inited; }

/** @brief:	定标参数向量 **/
const std::vector<double>& ACalAlgo::paramVect() const { return m_paramVect; }

double ACalAlgo::param(std::size_t pos) const {
  if (m_paramVect.size() > pos) {
    return m_paramVect.at(pos);
  }
  return 0.0;
}
