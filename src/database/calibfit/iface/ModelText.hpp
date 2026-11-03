#pragma once

#include <string>

#include "../core/Coefficients.hpp"
#include "../core/Domain.hpp"
#include "FittingEnumDef.hpp"

namespace calibfit {

// Human-readable coefficients. PC only: firmware links no text formatting.
std::string model_text(FittingAlgo algo, const Coefficients &c,
                       const Domain &domain);

}  // namespace calibfit
