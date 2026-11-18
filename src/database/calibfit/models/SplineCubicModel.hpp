#pragma once

#include <cmath>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/Piecewise.hpp"
#include "PolyModel.hpp"

namespace calibfit {

// C2 cubic regression spline fitted by least squares. With K interior knots,
// the basis is 1,t,t^2,t^3,(t-k1)_+^3,...,(t-kK)_+^3. In particular, K=0
// gives a full cubic polynomial, not a line. No natural-end constraints.
//
// Reuse the common polynomial solver to retain one mathematical definition
// and the same monotonicity and inverse-domain checks for every segment count.
// Wire payload remains [a,b,c,d] per segment, degree=0 for SplineCubic.
class SplineCubicModel final : public ICalibModel {
public:
  constexpr SplineCubicModel() {}

  std::size_t min_points(const FitOptions &options) const override {
    return 4 + options.knot_count;
  }

  bool accepts(const FitOptions &options) const override {
    return options.degree == 2 &&
           knots_acceptable(options, Limits::max_spline_segments);
  }

  bool fit(const double *x, const double *y, std::size_t n,
           const FitOptions &options, Coefficients &out) const override {
    FitOptions cubic = options;
    cubic.degree = 3;
    PolyModel model;
    if (!model.fit_regression(x, y, n, cubic, out))
      return false;
    // The SplineCubic wire type historically carries degree=0.
    out.degree = 0;
    return true;
  }

  double forward(const Coefficients &c, double x) const override {
    return solvers::segment_polynomial(c, x);
  }

  double inverse(const Coefficients &c, double y,
                 const Domain &d) const override {
    return solvers::invert(
        [&c](double x) { return solvers::segment_polynomial(c, x); }, y,
        d.low, d.high);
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
