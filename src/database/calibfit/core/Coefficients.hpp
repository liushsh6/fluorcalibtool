#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "Limits.hpp"

namespace calibfit {

struct Segment {
  float x0;
  float coeffs[Limits::max_segment_coefficients];
};

// The fitted state of every model, also the stored and transmitted format.
// Scalar models fill `scalars` in the order their own header documents.
// Spline, MultiLine and Poly fill `segments` and leave `scalars` empty.
struct Coefficients {
  float scalars[Limits::max_scalars];
  Segment segments[Limits::max_spline_segments];
  std::uint8_t scalar_count;
  std::uint8_t segment_count;
  std::uint8_t coeff_count;  // coefficients in each segment
  std::uint8_t degree;       // Poly only
};

inline void set_scalars(Coefficients &c, const double *values, int count) {
  c.scalar_count = std::uint8_t(count);
  for (int i = 0; i < count; ++i) c.scalars[i] = static_cast<float>(values[i]);
}

// The segment containing x; values before the first start use the first one.
inline const Segment &segment_at(const Coefficients &c, double x) {
  int i = 0;
  while (i + 1 < c.segment_count && x >= double(c.segments[i + 1].x0)) ++i;
  return c.segments[i];
}

inline bool scalars_valid(const Coefficients &c, int count) {
  if (c.scalar_count != count || c.segment_count != 0) return false;
  for (int i = 0; i < count; ++i)
    if (!std::isfinite(c.scalars[i])) return false;
  return true;
}

inline bool segments_valid(const Coefficients &c, std::size_t maxSegments,
                           int coefficients) {
  if (c.scalar_count != 0 || c.segment_count == 0 ||
      c.segment_count > maxSegments || c.coeff_count != coefficients)
    return false;
  for (int i = 0; i < c.segment_count; ++i) {
    const Segment &s = c.segments[i];
    if (!std::isfinite(s.x0) || (i && !(s.x0 > c.segments[i - 1].x0)))
      return false;
    for (int j = 0; j < coefficients; ++j)
      if (!std::isfinite(s.coeffs[j])) return false;
  }
  return true;
}

}  // namespace calibfit
