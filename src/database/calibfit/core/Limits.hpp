#pragma once

#include "ItemLimits.hpp"
#include <cstddef>

namespace calibfit {

struct Limits {
  static constexpr std::size_t max_points = ItemLimits::max_points;
  static constexpr std::size_t max_multiline_segments = 12;
  static constexpr std::size_t max_spline_segments = 15;
  static constexpr std::size_t max_scalars = 5;
  static constexpr std::size_t max_segment_coefficients = 6;
  static constexpr std::size_t max_proto_bytes = 512;
};

static_assert(Limits::max_points == ItemLimits::max_points, "point capacity");
static_assert(Limits::max_multiline_segments ==
                  ItemLimits::max_multiline_segments,
              "multiline capacity");
static_assert(Limits::max_spline_segments == ItemLimits::max_spline_segments,
              "spline capacity");
static_assert(ItemLimits::max_segments == Limits::max_spline_segments,
              "segment wire capacity");
static_assert(Limits::max_scalars == ItemLimits::max_scalars,
              "scalar capacity");
static_assert(Limits::max_segment_coefficients ==
                  ItemLimits::max_segment_coefficients,
              "coefficient capacity");
static_assert(Limits::max_proto_bytes == ItemLimits::max_coefficient_bytes,
              "coefficient wire buffer");

} // namespace calibfit
