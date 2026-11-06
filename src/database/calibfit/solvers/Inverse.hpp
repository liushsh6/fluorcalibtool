#pragma once

#include <cmath>
#include <limits>

namespace calibfit {
namespace solvers {

// Fixed 32-step bisection used by the logistic and exponential curves.
// direction is +1 for an increasing curve and -1 for a decreasing one.
// There is nothing to search in a range that is not finite and ordered.
template <class Forward>
inline double bisect(Forward forward, double y, double low, double high,
                     int direction) {
  if (!std::isfinite(low) || !std::isfinite(high) || !(low <= high))
    return std::numeric_limits<double>::quiet_NaN();
  double x0 = low, x1 = 0.0, x2 = high;
  for (int i = 0; i < 32; ++i) {
    x1 = (x0 + x2) / 2;
    if ((forward(x1) - y) * direction > 0)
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
