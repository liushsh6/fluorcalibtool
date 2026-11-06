#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "Limits.hpp"

namespace calibfit {

struct Segment {
  float x0; // 分段起始浓度；Spline/Poly 同时以此为局部多项式的展开原点。
  float coeffs
      [Limits::
           max_segment_coefficients]; // 段内系数：MultiLine 为 [k,b]；Spline/Poly 按 (x-x0) 升幂排列。
};

// The fitted state of every model, also the stored and transmitted format.
// Scalar models fill `scalars` in the order their own header documents.
// Spline, MultiLine and Poly fill `segments` and leave `scalars` empty.
struct Coefficients {
  float scalars
      [Limits::
           max_scalars]; // 标量模型参数，仅前 scalar_count 项有效，次序由具体模型定义。
  Segment segments
      [Limits::
           max_spline_segments]; // 分段模型参数，仅前 segment_count 段有效，按 x0 严格递增。
  std::uint8_t scalar_count;  // 有效标量参数个数；分段模型置 0。
  std::uint8_t segment_count; // 有效分段数；标量模型置 0。
  std::uint8_t coeff_count;   // 每段有效系数个数；标量模型置 0。
  std::uint8_t degree; // 仅 Poly 使用的多项式次数（2～5），其他模型置 0。
};

inline void set_scalars(Coefficients &c, const double *values, int count) {
  c.scalar_count = std::uint8_t(count);
  for (int i = 0; i < count; ++i)
    c.scalars[i] = static_cast<float>(values[i]);
}

// The segment containing x; values before the first start use the first one.
inline const Segment &segment_at(const Coefficients &c, double x) {
  int i = 0;
  while (i + 1 < c.segment_count && x >= double(c.segments[i + 1].x0))
    ++i;
  return c.segments[i];
}

// Validate the metadata that survives serialization, before reading any array.
// Unused metadata is zero so every accepted typed state has a wire roundtrip.
inline bool coefficients_valid(const Coefficients &c) {
  if (c.scalar_count > Limits::max_scalars ||
      c.segment_count > Limits::max_spline_segments ||
      c.coeff_count > Limits::max_segment_coefficients)
    return false;
  if (c.scalar_count) {
    if (c.segment_count || c.coeff_count || c.degree)
      return false;
    for (int i = 0; i < c.scalar_count; ++i)
      if (!std::isfinite(c.scalars[i]))
        return false;
    return true;
  }
  if (!c.segment_count || !c.coeff_count)
    return false;
  if (c.degree &&
      (c.degree < 2 || c.degree > 5 || c.coeff_count != c.degree + 1))
    return false;
  for (int i = 0; i < c.segment_count; ++i) {
    if (!std::isfinite(c.segments[i].x0) ||
        (i && !(c.segments[i].x0 > c.segments[i - 1].x0)))
      return false;
    for (int j = 0; j < c.coeff_count; ++j)
      if (!std::isfinite(c.segments[i].coeffs[j]))
        return false;
  }
  return true;
}

inline bool scalars_valid(const Coefficients &c, int count) {
  if (!coefficients_valid(c) || c.scalar_count != count || c.segment_count != 0)
    return false;
  for (int i = 0; i < count; ++i)
    if (!std::isfinite(c.scalars[i]))
      return false;
  return true;
}

inline bool segments_valid(const Coefficients &c, std::size_t maxSegments,
                           int coefficients, int degree = 0) {
  if (!coefficients_valid(c) || c.degree != degree || c.scalar_count != 0 ||
      c.segment_count == 0 || c.segment_count > maxSegments ||
      c.coeff_count != coefficients)
    return false;
  for (int i = 0; i < c.segment_count; ++i) {
    const Segment &s = c.segments[i];
    if (!std::isfinite(s.x0) || (i && !(s.x0 > c.segments[i - 1].x0)))
      return false;
    for (int j = 0; j < coefficients; ++j)
      if (!std::isfinite(s.coeffs[j]))
        return false;
  }
  return true;
}

} // namespace calibfit
