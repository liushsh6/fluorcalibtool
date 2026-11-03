#pragma once

#include <cstddef>

namespace calibfit {

struct Limits {
  static constexpr std::size_t max_points = 16;
  static constexpr std::size_t max_multiline_segments = 12;
  static constexpr std::size_t max_spline_segments = 15;
  static constexpr std::size_t max_scalars = 5;
  static constexpr std::size_t max_segment_coefficients = 6;
  static constexpr std::size_t max_proto_bytes = 512;
};

}  // namespace calibfit
