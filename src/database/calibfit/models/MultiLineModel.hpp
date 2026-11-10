#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/Piecewise.hpp"

namespace calibfit {

// Continuous segmented linear regression. Segment coefficients: k, b of the
// absolute line y = k*x + b.
class MultiLineModel final : public ICalibModel {
public:
  constexpr MultiLineModel() {}

  std::size_t min_points(const FitOptions &) const override { return 3; }

  bool accepts(const FitOptions &options) const override {
    return options.degree == 2 &&
           knots_acceptable(options, Limits::max_multiline_segments);
  }

  bool fit(const double *x, const double *y, std::size_t n,
           const FitOptions &options, Coefficients &out) const override {
    const std::size_t knotCount = options.knot_count;
    if (knotCount + 2 > n)
      return false;
    solvers::Data data;
    if (!solvers::prepare(x, y, n, options.knots, knotCount, data))
      return false;
    const double lo = data.left, span = data.span;

    // Design: y = a + b*t + sum(c_j * max(0, t - t_j)) on normalized t.
    const std::size_t dim = knotCount + 2;
    solvers::Design design{};
    std::array<double, solvers::MaxPoint> observed{};
    std::array<double, solvers::MaxDimension> coeff{};
    for (std::size_t i = 0; i < n; ++i) {
      const double t = data.x[i];
      design[i][0] = 1.0;
      design[i][1] = t;
      for (std::size_t j = 0; j < knotCount; ++j)
        design[i][j + 2] = std::max(0.0, t - data.knots[j + 1]);
      observed[i] = data.y[i];
    }
    if (!solvers::least_squares_inplace(design, observed, n, dim, coeff))
      return false;

    // Every slope must have the same nonzero sign for a unique inverse.
    std::array<double, Limits::max_multiline_segments> slopes{};
    double delta = coeff[1], direction = 0.0;
    for (std::size_t i = 0; i <= knotCount; ++i) {
      if (i)
        delta += coeff[i + 1];
      slopes[i] = delta / span;
      if (!std::isfinite(slopes[i]) || std::abs(slopes[i]) <= 1e-14)
        return false;
      if (i == 0)
        direction = slopes[i] > 0.0 ? 1.0 : -1.0;
      if (slopes[i] * direction <= 0.0)
        return false;
    }

    out.coeff_count = 2;
    double prevK = 0.0, prevB = 0.0;
    for (std::size_t i = 0; i <= knotCount; ++i) {
      const double x0 = i == 0 ? lo : options.knots[i - 1];
      const double k = static_cast<float>(slopes[i]);
      // Reuse the preceding piece's value to ensure continuity at joins.
      const double y0 = i == 0 ? coeff[0] : prevK * x0 + prevB;
      const double b = static_cast<float>(y0 - k * x0);
      if (!std::isfinite(k) || !std::isfinite(b) || k * direction <= 0.0)
        return false;
      Segment &segment = out.segments[out.segment_count++];
      segment.x0 = static_cast<float>(x0);
      segment.coeffs[0] = static_cast<float>(k);
      segment.coeffs[1] = static_cast<float>(b);
      prevK = k;
      prevB = b;
    }
    return true;
  }

  double forward(const Coefficients &c, double x) const override {
    if (!std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();
    const Segment &segment = segment_at(c, x);
    return double(segment.coeffs[0]) * x + double(segment.coeffs[1]);
  }

  double inverse(const Coefficients &c, double y,
                 const Domain &domain) const override {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const int n = c.segment_count;
    if (!std::isfinite(y))
      return nan;
    if (domain.valid()) {
      if (!valid_on_domain(c, domain))
        return nan;
      double endpoint;
      if (solvers::inverse_endpoint(
              [this, &c](double x) { return forward(c, x); }, y, domain,
              endpoint))
        return endpoint;
      const bool increasing = forward(c, domain.high) > forward(c, domain.low);
      for (int i = 0; i < n; ++i) {
        const Segment &segment = c.segments[i];
        const double left =
            i == 0 ? domain.low : std::max(domain.low, double(segment.x0));
        const double right =
            i + 1 == n ? domain.high
                       : std::min(domain.high, double(c.segments[i + 1].x0));
        if (left >= right)
          continue;
        const double k = segment.coeffs[0], b = segment.coeffs[1];
        const double yRight = k * right + b;
        if (right == domain.high || (increasing ? y <= yRight : y >= yRight)) {
          // Keep the analytical inverse so bisection rounding cannot move a
          // reference boundary to its neighbouring range. Clamp to this piece
          // to absorb accepted float rounding at a segment join.
          return clamp_value((y - b) / k, left, right);
        }
      }
      return nan;
    }
    const double firstSlope = c.segments[0].coeffs[0];
    if (firstSlope == 0.0)
      return nan;
    const double direction = firstSlope > 0.0 ? 1.0 : -1.0;
    for (int i = 0; i < n; ++i) {
      const Segment &segment = c.segments[i];
      const double k = segment.coeffs[0], b = segment.coeffs[1];
      if (k * direction <= 0.0)
        return nan;
      const double x = (y - b) / k;
      const double left = segment.x0;
      const double right = i + 1 < n ? double(c.segments[i + 1].x0)
                                     : std::numeric_limits<double>::infinity();
      if (x >= left - 1e-6 * std::max(1.0, std::abs(left)) &&
          x <= right + (std::isfinite(right)
                            ? 1e-6 * std::max(1.0, std::abs(right))
                            : 0))
        return x;
    }
    const Segment &first = c.segments[0];
    const double yStart =
        double(first.x0) * firstSlope + double(first.coeffs[1]);
    const Segment &end = c.segments[(y - yStart) * direction < 0.0 ? 0 : n - 1];
    return (y - double(end.coeffs[1])) / double(end.coeffs[0]);
  }

  bool valid(const Coefficients &c) const override {
    return segments_valid(c, Limits::max_multiline_segments, 2);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) &&
           solvers::valid_segment_domain(c, d);
  }
};

} // namespace calibfit
