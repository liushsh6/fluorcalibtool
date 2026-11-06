#pragma once

#include <algorithm>
#include <cmath>

namespace calibfit {
namespace solvers {

// Least-squares line. a[0] receives the slope and a[1] the intercept.
// Mean-centred sums avoid the cancellation in sum(x*x)-n*mean(x)^2.
inline bool line_fit(double *a, const double *x, const double *y, int n) {
  if (!a || !x || !y || n < 2)
    return false;

  double meanX = 0.0, meanY = 0.0;
  for (int i = 0; i < n; ++i) {
    if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
      return false;
    meanX += (x[i] - meanX) / (i + 1);
    meanY += (y[i] - meanY) / (i + 1);
  }
  double xx = 0.0, xy = 0.0, maxDx = 0.0;
  for (int i = 0; i < n; ++i) {
    const double dx = x[i] - meanX;
    xx += dx * dx;
    xy += dx * (y[i] - meanY);
    maxDx = std::max(maxDx, std::abs(dx));
  }
  // Constant or numerically indistinguishable x cannot define a slope.
  if (!std::isfinite(xx) || !std::isfinite(xy) || !(maxDx > 0.0) || !(xx > 0.0))
    return false;
  const double slope = xy / xx;
  const double intercept = meanY - slope * meanX;
  if (!std::isfinite(slope) || !std::isfinite(intercept))
    return false;
  a[0] = slope;
  a[1] = intercept;
  return true;
}

} // namespace solvers
} // namespace calibfit
