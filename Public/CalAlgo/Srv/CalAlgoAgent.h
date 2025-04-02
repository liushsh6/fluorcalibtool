#ifndef PUB_CALALGO_NONLINEAR_AGENT_CALALGOAGENT_H
#define PUB_CALALGO_NONLINEAR_AGENT_CALALGOAGENT_H

#include "CalAlgo/Abs/ICalAlgoCreator.h"
#include "Utils/Singleton.h"

class NonlinearAgent;

class CalAlgoAgent : public Singleton<CalAlgoAgent>, public ICalAlgoCreator {
 public:
  friend class Singleton<CalAlgoAgent>;

  virtual std::shared_ptr<ICalAlgo> create(
      ECalibrateMethod calMethod) const override;

 private:
  CalAlgoAgent();
  CalAlgoAgent(const CalAlgoAgent&) = delete;
  CalAlgoAgent& operator=(const CalAlgoAgent&) = delete;
};

#endif  // PUB_CALALGO_NONLINEAR_AGENT_CALALGOAGENT_H
