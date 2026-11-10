#pragma once

#include <cmath>

namespace calibfit {

// 1/(1+exp(exponent)), without overflowing or imposing an artificial plateau.
inline double logistic_fraction(double exponent) {
  if (exponent >= 0.0) {
    const double tail = std::exp(-exponent);
    return tail / (1.0 + tail);
  }
  return 1.0 / (1.0 + std::exp(exponent));
}

// Blend both asymptotes without subtracting a nearly-unit sigmoid from one.
inline double logistic_blend(double low, double high, double exponent) {
  if (exponent >= 0.0) {
    const double tail = std::exp(-exponent);
    return (low + high * tail) / (1.0 + tail);
  }
  const double tail = std::exp(exponent);
  return (low * tail + high) / (1.0 + tail);
}

} // namespace calibfit
