#include "CalAlgoFactory.h"

#include "CalAlgo/Linear/Linear1P.h"
#include "CalAlgo/Linear/Linear2P.h"
#include "CalAlgo/Nonlinear/Impl/Exp5P.h"
#include "CalAlgo/Nonlinear/Impl/Logic4P.h"
#include "CalAlgo/Nonlinear/Impl/Logic5P.h"
#include "CalAlgo/Nonlinear/Impl/Poly5P.h"

REGIST_CALALGO_NS(ECalibrateMethod, OnePointLinear, Linear1P)
REGIST_CALALGO_NS(ECalibrateMethod, TwoPointLinear, Linear2P)
REGIST_CALALGO_NS(ECalibrateMethod, FourPointLogic, Logic4P)
REGIST_CALALGO_NS(ECalibrateMethod, FivePointLogic, Logic5P)
REGIST_CALALGO_NS(ECalibrateMethod, FivePointExp, Exp5P)

/** 2024-8-8: mainPoint required at calcR. but singlebio none
REGIST_CALALGO_NS(ECalibrateMethod, FivePointPoly, Poly5P)
**/

CalAlgoFactory::CalAlgoFactory() {}

bool CalAlgoFactory::regist(ECalibrateMethod calMethod, CalAlgoCreate creator) {
  m_calCreateMap[calMethod] = creator;
  return true;
}

std::shared_ptr<ICalAlgo> CalAlgoFactory::create(
    ECalibrateMethod calMethod) const {
  if (m_calCreateMap.count(calMethod)) {
    CalAlgoCreate creator = m_calCreateMap.at(calMethod);
    if (nullptr != creator) {
      return creator();
    }
  }
  return std::shared_ptr<ICalAlgo>();
}
