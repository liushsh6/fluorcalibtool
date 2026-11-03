#pragma once

#include "FittingEnumDef.hpp"
#include "ICalibModel.hpp"

namespace calibfit {

// The constant model object of an algorithm, or nullptr for an unknown value.
const ICalibModel *model_for(FittingAlgo algo);

}  // namespace calibfit
