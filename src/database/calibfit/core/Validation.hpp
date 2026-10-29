#pragma once
#include <cmath>
#include <cstddef>

namespace calibfit {
namespace core {

// No implicit sample filtering: every displayed calibrator participates in fitting.
inline bool valid_samples(const double* x, const double* y,
                          std::size_t n, std::size_t minimum,
                          std::size_t maximum) {
  if (!x || !y || n < minimum || n > maximum) return false;
  for (std::size_t i=0;i<n;++i)
    if (!std::isfinite(x[i]) || !std::isfinite(y[i])) return false;
  return true;
}

}  // namespace core
}  // namespace calibfit
