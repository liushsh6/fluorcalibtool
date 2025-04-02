#ifndef PUB_CALALGO_NONLINEAR_FACTORY_CALALGOFACTORY_H
#define PUB_CALALGO_NONLINEAR_FACTORY_CALALGOFACTORY_H

#include <memory>

#include "CalAlgo/Abs/ICalAlgoCreator.h"
#include "Common/GlobalEnum.h"
#include "Utils/Singleton.h"

class CalAlgoFactory : public Singleton<CalAlgoFactory>,
                       public ICalAlgoCreator {
 public:
  friend class Singleton<CalAlgoFactory>;
  bool regist(ECalibrateMethod calMethod, CalAlgoCreate creator);

  std::shared_ptr<ICalAlgo> create(ECalibrateMethod calMethod) const;

 private:
  CalAlgoFactory();
  CalAlgoFactory(const CalAlgoFactory&) = delete;
  CalAlgoFactory& operator=(const CalAlgoFactory&) = delete;

 private:
  /** @brief:   <ECalibrateMethod, CreateFunc> **/
  std::map<ECalibrateMethod, CalAlgoCreate> m_calCreateMap;
};

#define CalAlgoFtyInst CalAlgoFactory::instance()

template <class ALGO>
std::shared_ptr<ICalAlgo> AlgoSingleton() {
  // return std::dynamic_pointer_cast<ICalAlgo>(std::make_shared<typename
  // ALGO>());
  return std::dynamic_pointer_cast<ICalAlgo>(std::make_shared<ALGO>());
}

/************************************************************
 * Register CalAlgo
 ************************************************************/
#define REGIST_CALALGO(calMethod, type)     \
  static bool __regFlag4##calMethod##type = \
      CalAlgoFactory::instance().regist(calMethod, AlgoSingleton<type>);

#define REGIST_CALALGO_NS(NS, calMethod, type) \
  static bool __regFlag4##calMethod##type =    \
      CalAlgoFactory::instance().regist(NS::calMethod, AlgoSingleton<type>);

#endif  // PUB_CALALGO_NONLINEAR_FACTORY_CALALGOFACTORY_H
