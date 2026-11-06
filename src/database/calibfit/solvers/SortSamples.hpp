#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include "../core/Limits.hpp"

namespace calibfit {
namespace solvers {

// Copies the samples in ascending concentration. Fits that take their starting
// point or baseline from particular points use this to ignore the row order.
inline void sort_samples(const double *x, const double *y, std::size_t n,
                         double *sortedX, double *sortedY) {
  std::array<std::pair<double, double>, Limits::max_points> sorted{};
  for (std::size_t i = 0; i < n; ++i)
    sorted[i] = std::make_pair(x[i], y[i]);
  std::sort(sorted.begin(), sorted.begin() + n);
  for (std::size_t i = 0; i < n; ++i) {
    sortedX[i] = sorted[i].first;
    sortedY[i] = sorted[i].second;
  }
}

} // namespace solvers
} // namespace calibfit
