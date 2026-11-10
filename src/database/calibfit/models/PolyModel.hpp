#pragma once

#include <cmath>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/Piecewise.hpp"

namespace calibfit {

// Polynomial regression of degree 2..5. Without knots it is one global
// polynomial; with knots the pieces join at C^(degree-1). A strictly monotone
// fit is required for an unambiguous inverse.
// Segment coefficients: ascending powers of (x-x0).
class PolyModel final : public ICalibModel {
public:
  constexpr PolyModel() {}

  std::size_t min_points(const FitOptions &options) const override {
    return options.degree + 1;
  }

  bool accepts(const FitOptions &options) const override {
    return options.degree >= 2 && options.degree <= 5 &&
           knots_acceptable(options, Limits::max_multiline_segments);
  }

  bool fit(const double *x, const double *y, std::size_t n,
           const FitOptions &options, Coefficients &out) const override {
    const std::size_t degree = options.degree, knotCount = options.knot_count;
    solvers::Data data;
    if (!solvers::prepare(x, y, n, options.knots, knotCount, data) ||
        n < degree + 1 + knotCount)
      return false;
    const std::size_t dim = degree + 1 + knotCount;
    solvers::Design design{};
    for (std::size_t i = 0; i < n; ++i) {
      const double t = data.x[i];
      double power = 1;
      for (std::size_t j = 0; j <= degree; ++j) {
        design[i][j] = power;
        power *= t;
      }
      for (std::size_t j = 0; j < knotCount; ++j) {
        const double h = std::max(0.0, t - data.knots[j + 1]);
        design[i][degree + 1 + j] = std::pow(h, int(degree));
      }
    }
    std::array<double, solvers::MaxDimension> coeff{};
    if (!solvers::least_squares_inplace(design, data.y, n, dim, coeff))
      return false;

    out.degree = std::uint8_t(degree);
    out.coeff_count = std::uint8_t(degree + 1);
    double direction = 0.0;
    for (std::size_t i = 0; i < data.segments; ++i) {
      const double t = data.knots[i];
      const double width = data.knots[i + 1] - t;
      solvers::PowerCoefficients local{};
      for (std::size_t j = 0; j <= degree; ++j) {
        for (std::size_t k = j; k <= degree; ++k)
          local[j] +=
              coeff[k] * solvers::binomial(k, j) * std::pow(t, int(k - j));
        for (std::size_t k = 0; k < knotCount; ++k) {
          if (i <= k)
            continue;
          const double h = t - data.knots[k + 1];
          local[j] += coeff[degree + 1 + k] * solvers::binomial(degree, j) *
                      std::pow(h, int(degree - j));
        }
      }
      if (!solvers::monotone_power_polynomial(local, unsigned(degree), width,
                                              direction))
        return false;
      Segment &segment = out.segments[out.segment_count++];
      segment.x0 = static_cast<float>(data.left + t * data.span);
      for (std::size_t j = 0; j <= degree; ++j)
        segment.coeffs[j] =
            static_cast<float>(local[j] / std::pow(data.span, int(j)));
    }
    return true;
  }

  double forward(const Coefficients &c, double x) const override {
    return solvers::segment_polynomial(c, x);
  }

  double inverse(const Coefficients &c, double y,
                 const Domain &d) const override {
    return solvers::invert(
        [&c](double x) { return solvers::segment_polynomial(c, x); }, y, d.low,
        d.high);
  }

  bool valid(const Coefficients &c) const override {
    return c.degree >= 2 && c.degree <= 5 &&
           segments_valid(c, Limits::max_multiline_segments, c.degree + 1,
                          c.degree);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) &&
           solvers::valid_segment_domain(c, d);
  }
};

} // namespace calibfit
