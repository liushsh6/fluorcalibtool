#pragma once

#include <cmath>
#include <cstddef>

namespace calibfit {

// Fit inputs that are not samples. Scalar models accept only the defaults.
struct FitOptions {
  const double *knots;     // interior breakpoints of a segmented fit
  std::size_t knot_count;
  unsigned degree;         // Poly: 2..5

  FitOptions() : knots(nullptr), knot_count(0), degree(2) {}
};

// Strictly increasing finite knots, fewer than `limit`.
inline bool knots_acceptable(const FitOptions &options, std::size_t limit) {
  if (options.knot_count >= limit || (options.knot_count && !options.knots))
    return false;
  for (std::size_t i = 0; i < options.knot_count; ++i)
    if (!std::isfinite(options.knots[i]) ||
        (i && !(options.knots[i] > options.knots[i - 1])))
      return false;
  return true;
}

}  // namespace calibfit
