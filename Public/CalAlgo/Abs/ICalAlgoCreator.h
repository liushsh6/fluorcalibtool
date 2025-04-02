#ifndef PUB_CALALGO_ABS_ICALALGOCREATOR_H
#define PUB_CALALGO_ABS_ICALALGOCREATOR_H

#include <memory>

#include "ICalAlgo.h"

class ICalAlgoCreator {
 public:
  virtual ~ICalAlgoCreator() = default;
  virtual std::shared_ptr<ICalAlgo> create(
      ECalibrateMethod calMethod) const = 0;
};

typedef std::shared_ptr<ICalAlgo> (*CalAlgoCreate)();

#endif  // PUB_CALALGO_ABS_ICALALGOCREATOR_H
