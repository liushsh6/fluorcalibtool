#include "CalAlgoAgent.h"

#include <memory>

#include "CalAlgo/Linear/Linear1P.h"
#include "CalAlgo/Linear/Linear2P.h"
#include "CalAlgo/Nonlinear/Agent/NonlinearAgent.h"

CalAlgoAgent::CalAlgoAgent() {}

std::shared_ptr<ICalAlgo> CalAlgoAgent::create(
    ECalibrateMethod calMethod) const {
  switch (calMethod) {
    case ECalibrateMethod::OnePointLinear: {
      return std::dynamic_pointer_cast<ICalAlgo>(std::make_shared<Linear1P>());
    }
    case ECalibrateMethod::TwoPointLinear: {
      return std::dynamic_pointer_cast<ICalAlgo>(std::make_shared<Linear2P>());
    }
    case ECalibrateMethod::FourPointLogic:
    case ECalibrateMethod::FivePointLogic:
    case ECalibrateMethod::FivePointExp:
      /** 2024-8-8: mainPoint required at calcR. but singlebio none
    case ECalibrateMethod::FivePointPoly: **/
      {
        std::shared_ptr<NonlinearAgent> ptr =
            std::make_shared<NonlinearAgent>();
        ptr->setCalMethod(calMethod);
        return std::dynamic_pointer_cast<ICalAlgo>(ptr);
      }
  }
  return std::shared_ptr<ICalAlgo>();
}
