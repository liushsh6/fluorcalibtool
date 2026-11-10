#pragma once

#include <cmath>
#include <limits>

#include "../core/Domain.hpp"

namespace calibfit {
namespace solvers {

// A caller must establish monotonicity first. Compare the actual endpoint
// responses before an analytical inverse can overflow outside its range.
template <class Forward>
inline bool inverse_endpoint(Forward forward, double y, const Domain &domain,
                             double &result) {
  if (!domain.valid() || !std::isfinite(y))
    return false;
  const double left = forward(domain.low), right = forward(domain.high);
  if (!std::isfinite(left) || !std::isfinite(right))
    return false;
  if (domain.low == domain.high) {
    result = domain.low;
    return true;
  }
  if (left == right)
    return false;
  const bool rising = right > left;
  if ((rising && y <= left) || (!rising && y >= left)) {
    result = domain.low;
    return true;
  }
  if ((rising && y >= right) || (!rising && y <= right)) {
    result = domain.high;
    return true;
  }
  return false;
}

// Fixed 32-step bisection used by the logistic and exponential curves.
// direction is +1 for an increasing curve and -1 for a decreasing one.
// There is nothing to search in a range that is not finite and ordered.
template <class Forward>
inline double bisect(Forward forward, double y, double low, double high,
                     int direction) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!std::isfinite(y) || !std::isfinite(low) || !std::isfinite(high) ||
      !(low <= high) || (direction != 1 && direction != -1))
    return nan;
  const double yl = forward(low), yr = forward(high);
  if (!std::isfinite(yl) || !std::isfinite(yr))
    return nan;
  if (low == high)
    return low;
  if ((yr - yl) * direction <= 0.0)
    return nan;
  if ((y - yl) * direction <= 0.0)
    return low;
  if ((y - yr) * direction >= 0.0)
    return high;
  double x0 = low, x1 = 0.0, x2 = high;
  for (int i = 0; i < 32; ++i) {
    x1 = x0 + (x2 - x0) / 2;
    const double value = forward(x1);
    if (!std::isfinite(value))
      return nan;
    if (value == y)
      return x1;
    if ((value - y) * direction > 0)
      x2 = x1;
    else
      x0 = x1;
  }
  return x1;
}

// Bisection of a curve known to be monotone on [lo,hi]. Responses beyond the
// endpoint values map to the endpoint in the direction of the response.
template <class Forward>
inline double invert(Forward forward, double y, double lo, double hi) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!std::isfinite(y) || !std::isfinite(lo) || !std::isfinite(hi) ||
      !(hi > lo))
    return nan;
  const double yl = forward(lo), yr = forward(hi);
  if (!std::isfinite(yl) || !std::isfinite(yr) || yl == yr)
    return nan;
  const bool growing = yr > yl;
  if ((growing && y <= yl) || (!growing && y >= yl))
    return lo;
  if ((growing && y >= yr) || (!growing && y <= yr))
    return hi;
  for (int k = 0; k < 65; ++k) {
    const double mid = lo + (hi - lo) * .5;
    const double ym = forward(mid);
    if (!std::isfinite(ym))
      return nan;
    if ((ym < y) == growing)
      lo = mid;
    else
      hi = mid;
  }
  return lo + (hi - lo) * .5;
}

} // namespace solvers
} // namespace calibfit
