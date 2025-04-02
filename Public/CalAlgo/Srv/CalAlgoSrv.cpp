#include "CalAlgoSrv.h"

#include "CalAlgo/Srv/CalAlgoAgent.h"
#include "CalAlgo/Srv/CalAlgoFactory.h"

CalAlgoSrv::CalAlgoSrv() {}

bool CalAlgoSrv::reset(
    ECalibrateMethod calMethod,
    const std::vector<std::pair<double, double>>& calibRCVect) {
  return create(calMethod) && (m_ptr->init(calibRCVect));
}

bool CalAlgoSrv::reset(ECalibrateMethod calMethod,
                       const std::vector<double>& paramVect) {
  return create(calMethod) && m_ptr->init(paramVect);
}

std::shared_ptr<ICalAlgo> CalAlgoSrv::operator->() { return m_ptr; }

std::shared_ptr<ICalAlgo> CalAlgoSrv::ptr() { return m_ptr; }

bool CalAlgoSrv::create(ECalibrateMethod calMethod) {
#if 0
  ICalAlgoCreator* creator = &CalAlgoFactory::instance();
#else
  ICalAlgoCreator* creator = &CalAlgoAgent::instance();
#endif
  if (nullptr == creator) {
    LOG_WARN << "build calibrate algo creator failed";
    return false;
  }
  m_ptr = creator->create(calMethod);
  if (nullptr == m_ptr) {
    LOG_WARN << "create calibrate algo failed";
    return false;
  }
  return true;
}
