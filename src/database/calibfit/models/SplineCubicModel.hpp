#pragma once

#include <cmath>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/Piecewise.hpp"

namespace calibfit {

// Natural cubic spline on configured knots, fitted by least squares over every
// calibrator. Spans join at C2. Segment coefficients: ascending powers of (x-x0).
class SplineCubicModel final : public ICalibModel {
public:
  constexpr SplineCubicModel() {}

  std::size_t min_points(const FitOptions &) const override { return 4; }

  bool accepts(const FitOptions &options) const override {
    return options.degree == 2 && options.knot_count > 0 &&
           knots_acceptable(options, Limits::max_spline_segments);
  }

  bool fit(const double *x, const double *y, std::size_t n,
           const FitOptions &options, Coefficients &out) const override {
    solvers::Data data;
    if (!solvers::prepare(x, y, n, options.knots, options.knot_count, data) ||
        n < data.segments + 1)
      return false;
    solvers::Design design{};
    const std::size_t dim = data.segments + 1;
    for (std::size_t i = 0; i < n; ++i)
      for (std::size_t j = 0; j < dim; ++j)
        design[i][j] = solvers::natural_basis(data, j, data.x[i]);
    std::array<double, solvers::MaxDimension> coeff{};
    if (!solvers::least_squares_inplace(design, data.y, n, dim, coeff))
      return false;

    out.coeff_count = 4;
    double direction = 0.0;
    for (std::size_t i = 0; i < data.segments; ++i) {
      const double t = data.knots[i];
      double c = 0.0, b = 0.0, a = 0.0, d = 0.0;
      const double inside = t + (data.knots[i + 1] - t) * 1e-8;
      for (std::size_t j = 0; j < dim; ++j) {
        c += coeff[j] * solvers::natural_basis(data, j, t, 0);
        b += coeff[j] * solvers::natural_basis(data, j, t, 1);
        a += coeff[j] * solvers::natural_basis(data, j, t, 2) * .5;
        d += coeff[j] * solvers::natural_basis(data, j, inside, 3) / 6.0;
      }
      b /= data.span;
      a /= data.span * data.span;
      d /= data.span * data.span * data.span;
      const double width = (data.knots[i + 1] - t) * data.span;
      if (!solvers::monotone_polynomial(b, a, d, width, direction))
        return false;

      Segment &segment = out.segments[out.segment_count++];
      segment.x0 = static_cast<float>(data.left + t * data.span);
      segment.coeffs[0] = static_cast<float>(c);
      segment.coeffs[1] = static_cast<float>(b);
      segment.coeffs[2] = static_cast<float>(a);
      segment.coeffs[3] = static_cast<float>(d);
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
    return segments_valid(c, Limits::max_spline_segments, 4);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) &&
           solvers::valid_segment_domain(c, d);
  }
};

} // namespace calibfit
