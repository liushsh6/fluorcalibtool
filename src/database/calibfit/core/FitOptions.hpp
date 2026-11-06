#pragma once

#include <cmath>
#include <cstddef>

namespace calibfit {

// Fit inputs that are not samples. Scalar models accept only the defaults.
struct FitOptions {
  const double
      *knots; // 分段拟合的内部浓度断点数组；借用调用方内存，须在拟合期间有效。
  std::size_t knot_count; // knots 中的有效断点数；断点必须有限且严格递增。
  unsigned degree;        // Poly 多项式次数，取 2～5；其他模型使用默认值 2。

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

} // namespace calibfit
