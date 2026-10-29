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
  bool nondegenerate() const { return valid() && low < high; }
  double clamp(double value) const {
    if (!std::isfinite(value) || !valid()) return value;
    return std::max(low, std::min(high, value));
  }
};

}  // namespace core
}  // namespace calibfit
