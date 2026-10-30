#pragma once
#include <algorithm>
#include <cmath>
#include <limits>

namespace calibfit {
namespace core {

struct Domain {
  double low = 0.0;
  double high = 0.0;
  bool valid() const {
    return std::isfinite(low) && std::isfinite(high) && low <= high;
  }
  // Concentration limits are persisted as protobuf float endpoints.
  // Distinct valid double endpoints must remain distinct after rounding.
  bool representable_as_float() const {
    if (!valid()) return false;
    const double limit=static_cast<double>(std::numeric_limits<float>::max());
    if (low < -limit || high > limit) return false;
    return low == high ||
           static_cast<float>(low) < static_cast<float>(high);
  }
  bool nondegenerate() const { return valid() && low < high; }
  double clamp(double value) const {
    if (!std::isfinite(value) || !valid()) return value;
    return std::max(low, std::min(high, value));
  }
};

}  // namespace core
}  // namespace calibfit
