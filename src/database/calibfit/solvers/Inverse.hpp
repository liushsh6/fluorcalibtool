#pragma once
#include "../core/Domain.hpp"
#include <cmath>
#include <limits>

namespace calibfit {
namespace solvers {

// Bisection of a known-monotone function, handles increasing and decreasing
// response and clamps only when y lies outside the attained endpoint range.
template <class Forward>
inline double inverse_monotone(Forward forward, double y,
                               core::Domain domain, int iterations=65) {
  const double nan=std::numeric_limits<double>::quiet_NaN();
  if (!std::isfinite(y) || !domain.nondegenerate()) return nan;
  double lo=domain.low, hi=domain.high;
  const double yl=forward(lo), yh=forward(hi);
  if (!std::isfinite(yl) || !std::isfinite(yh) || yl==yh) return nan;
  const bool increasing=yh>yl;
  if ((increasing && y<=yl)||(!increasing && y>=yl)) return lo;
  if ((increasing && y>=yh)||(!increasing && y<=yh)) return hi;
  if (iterations<1) return nan;
  for (int i=0;i<iterations;++i) {
    const double mid=lo+(hi-lo)*0.5;
    const double ym=forward(mid);
    if (!std::isfinite(ym)) return nan;
    if ((ym<y)==increasing) lo=mid; else hi=mid;
  }
  return lo+(hi-lo)*0.5;
}
}  // namespace solvers
}  // namespace calibfit
