#pragma once

#include <string>

#include "../core/Coefficients.hpp"
#include "../core/Domain.hpp"
#include "FittingEnumDef.hpp"

namespace calibfit {

// Scalar names in stored order, up to Limits::max_scalars; nullptr for segmented algorithms.
const char *const *scalar_parameter_names(FittingAlgo algo);

// Human-readable coefficients. PC only: firmware links no text formatting.
std::string model_text(FittingAlgo algo, const Coefficients &c,
                       const Domain &domain);

} // namespace calibfit
