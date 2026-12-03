#pragma once

#include <cmath>
#include <limits>

namespace calibfit {

inline double clamp_value(double value, double low, double high) {
  if (value < low)
    return low;
  if (high < value)
    return high;
  return value;
}

// Force an actual binary32 store before widening again. Some optimized
// compilers can otherwise retain the double in a float-to-double round trip.
// Reject values outside the finite wire range before narrowing.
inline double wire_float(double value) {
  if (!std::isfinite(value) ||
      std::fabs(value) > double(std::numeric_limits<float>::max()))
    return std::numeric_limits<double>::quiet_NaN();
  volatile float stored = static_cast<float>(value);
  return static_cast<double>(stored);
}

// The linear range. It limits inverse results only, and a range that is not a
// finite low <= high leaves them unbounded so the curve stays usable.
struct Domain {
  double low; // 反算浓度的限幅下界；与 high 均有限且 low <= high 时才启用限幅。
  double high; // 反算浓度的限幅上界；默认 NaN 表示尚未配置有效范围。

  constexpr Domain()
      : low(std::numeric_limits<double>::quiet_NaN()),
        high(std::numeric_limits<double>::quiet_NaN()) {}
  constexpr Domain(double lowLimit, double highLimit)
      : low(lowLimit), high(highLimit) {}

  bool valid() const {
    return std::isfinite(low) && std::isfinite(high) && low <= high;
  }
  Domain wire() const {
    return Domain(wire_float(low), wire_float(high));
  }
  double clamp(double x) const {
    return std::isfinite(x) && valid() ? clamp_value(x, low, high) : x;
  }
};

} // namespace calibfit
