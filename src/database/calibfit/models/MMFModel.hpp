#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../core/StableMath.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/Sigmoid4Fit.hpp"

namespace calibfit {

// y = (a*b + c*x^d) / (b + x^d). Scalars: a, b, c, d.
class MMFModel final : public ICalibModel {
public:
  constexpr MMFModel() {}

  std::size_t min_points(const FitOptions &) const override { return 4; }

  // Same normalized sigmoid family and QR solver as four-parameter logistic.
  bool fit(const double *x, const double *y, std::size_t n,
           const FitOptions &options, Coefficients &out) const override {
    FitDiagnostics diagnostics;
    return fit_with_diagnostics(x, y, n, options, out, diagnostics);
  }

  bool fit_with_diagnostics(const double *x, const double *y, std::size_t n,
                            const FitOptions &, Coefficients &out,
                            FitDiagnostics &diagnostics) const override {
    return solvers::fit_sigmoid4(*this, true, x, y, n, out, diagnostics);
  }

  double forward(const Coefficients &p, double x) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2],
                 d = p.scalars[3];
    if (!(x >= 0.0) || !(b > 0.0) || !(d > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0)
      return a;
    return logistic_blend(a, c, std::log(b) - d * std::log(x));
  }

  // x = (b*(y-a)/(c-y))^(1/d), for y between the two asymptotes.
  double inverse(const Coefficients &p, double y,
                 const Domain &domain) const override {
    if (!std::isfinite(y))
      return std::numeric_limits<double>::quiet_NaN();
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2],
                 d = p.scalars[3];
    if (!(b > 0.0) || !(d > 0.0) || a == c)
      return std::numeric_limits<double>::quiet_NaN();

    // The curve runs from a at x=0 to c at large x.
    const bool increasing = c > a;
    double low = 0.0, high = 0.0;
    if (domain.valid()) {
      if (!valid_on_domain(p, domain))
        return std::numeric_limits<double>::quiet_NaN();
      low = forward(p, domain.low);
      high = forward(p, domain.high);
      if (increasing ? y <= low : y >= low)
        return domain.low;
      if (increasing ? y >= high : y <= high)
        return domain.high;
    }
    if (y <= std::min(a, c))
      return increasing ? domain.low : domain.high;
    if (y >= std::max(a, c))
      return increasing ? domain.high : domain.low;

    const double q = b * (y - a) / (c - y);
    const double x = q > 0.0 && std::isfinite(q)
                         ? std::exp(std::log(q) / d)
                         : std::numeric_limits<double>::quiet_NaN();
    if (domain.valid()) {
      // Opposite, large asymptotes can round q to almost 1. Dividing its
      // inaccurate log by a tiny exponent amplifies that cancellation. Check
      // the actual stored forward curve before using the analytical result;
      // use the existing bounded search when it cannot reproduce y.
      const double candidate = domain.clamp(x);
      const double response = forward(p, candidate);
      const double magnitude = std::max(std::fabs(y),
          std::max(std::fabs(low), std::fabs(high)));
      const double tolerance = 64 * std::numeric_limits<double>::epsilon() * magnitude;
      if (std::isfinite(candidate) && std::isfinite(response) &&
          std::fabs(response - y) <= tolerance)
        return candidate;
      const double bounded = solvers::bisect(
          [this, &p](double value) { return forward(p, value); },
          y, domain.low, domain.high, increasing ? 1 : -1);
      const double boundedResponse = forward(p, bounded);
      // On a very steep curve the 32-step search may have less concentration
      // resolution than the analytic answer. Retain whichever reproduces the
      // stored response more accurately.
      if (std::isfinite(candidate) && std::isfinite(response) &&
          (!std::isfinite(boundedResponse) ||
           std::fabs(response - y) < std::fabs(boundedResponse - y)))
        return candidate;
      return bounded;
    }
    return std::isfinite(x) && x > 0.0 ? x
        : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 4);
  }

  bool valid_on_domain(const Coefficients &c,
                       const Domain &domain) const override {
    return ICalibModel::valid_on_domain(c, domain) && domain.low >= 0.0 &&
           c.scalars[1] > 0.0f && c.scalars[3] > 0.0f &&
           c.scalars[0] != c.scalars[2];
  }
};

} // namespace calibfit
