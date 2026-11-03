#pragma once

#include <cmath>
#include <limits>

namespace calibfit {

inline double clamp_value(double value, double low, double high) {
  if (value < low) return low;
  if (high < value) return high;
  return value;
}

// The linear range. It limits inverse results only, and a range that is not a
// finite low <= high leaves them unbounded so the curve stays usable.
struct Domain {
  double low;
  double high;

  constexpr Domain()
      : low(std::numeric_limits<double>::quiet_NaN()),
        high(std::numeric_limits<double>::quiet_NaN()) {}
  constexpr Domain(double lowLimit, double highLimit)
      : low(lowLimit), high(highLimit) {}

  bool valid() const {
    return std::isfinite(low) && std::isfinite(high) && low <= high;
  }
  double clamp(double x) const {
    return std::isfinite(x) && valid() ? clamp_value(x, low, high) : x;
  }
};

}  // namespace calibfit
