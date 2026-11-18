#pragma once

#include <cmath>

#include "../iface/ICalibModel.hpp"
#include "../solvers/ElisaPolynomialFit.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/Piecewise.hpp"
#include "../solvers/SortSamples.hpp"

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
    if (fit_compatible(x, y, n, options, out))
      return true;
    return fit_regression(x, y, n, options, out);
  }

private:
  // Release compatibility scratch storage before entering the independent QR
  // fallback. Inlining would retain that scratch in the fallback's stack chain.
#if defined(__GNUC__) || defined(__clang__)
  __attribute__((noinline))
#elif defined(_MSC_VER)
  __declspec(noinline)
#endif
  bool fit_compatible(const double *x, const double *y, std::size_t n,
                      const FitOptions &options, Coefficients &out) const {
    if (options.knot_count == 0 && options.degree >= 2 && options.degree <= 5 &&
        x && y && n >= options.degree + 1 && n <= Limits::max_points) {
      for (std::size_t i = 0; i < n; ++i)
        if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
          return false;
      double orderedX[Limits::max_points], orderedY[Limits::max_points];
      solvers::sort_samples(x, y, n, orderedX, orderedY);
      double global[6] = {};
      bool distinct = true;
      for (std::size_t i = 0; i < n; ++i)
        distinct = distinct && std::isfinite(orderedX[i]) &&
                   std::isfinite(orderedY[i]) &&
                   (i == 0 || orderedX[i] > orderedX[i - 1]);
      if (std::fabs(orderedX[0]) > std::numeric_limits<float>::max())
        return false;
      if (distinct && solvers::elisa_polynomial_fit(orderedX, orderedY, n,
                                                    options.degree, global)) {
        Coefficients candidate = {};
        candidate.degree = std::uint8_t(options.degree);
        candidate.segment_count = 1;
        candidate.coeff_count = std::uint8_t(options.degree + 1);
        const double x0 = static_cast<float>(orderedX[0]);
        candidate.segments[0].x0 = static_cast<float>(x0);
        bool finite = std::isfinite(x0);
        for (unsigned j = 0; j <= options.degree; ++j) {
          double local = 0;
          for (unsigned k = j; k <= options.degree; ++k)
            local +=
                global[k] * solvers::binomial(k, j) * std::pow(x0, int(k - j));
          finite = finite && std::isfinite(local) &&
                   std::fabs(local) <= std::numeric_limits<float>::max();
          if (finite)
            candidate.segments[0].coeffs[j] = static_cast<float>(local);
        }
        const Domain domain(orderedX[0], orderedX[n - 1]);
        if (finite && valid_on_domain(candidate, domain)) {
          const auto original = [&](double at) {
            double response = global[options.degree];
            for (int j = int(options.degree) - 1; j >= 0; --j)
              response = response * at + global[j];
            return response;
          };
          const double left = original(domain.low),
                       right = original(domain.high);
          const double responseTolerance =
              1e-4 * std::fabs(right - left) +
              64.0 * std::numeric_limits<double>::epsilon() *
                  std::max(std::fabs(left), std::fabs(right));
          bool usable =
              std::isfinite(left) && std::isfinite(right) && left != right;
          for (unsigned i = 0; usable && i <= 1024; ++i) {
            const double at =
                domain.low + (domain.high - domain.low) * i / 1024.;
            const double response = forward(candidate, at);
            const double recovered = inverse(candidate, response, domain);
            const double source = original(at);
            usable =
                std::isfinite(response) && std::isfinite(recovered) &&
                std::isfinite(source) &&
                std::fabs(response - source) <= responseTolerance &&
                std::fabs(recovered - at) <= 1e-4 * (domain.high - domain.low);
          }
          if (usable) {
            out = candidate;
            return true;
          }
        }
      }
    }
    return false;
  }

public:
  // Explicit normalized QR path shared with the regression-spline model.
  bool fit_regression(const double *x, const double *y, std::size_t n,
                      const FitOptions &options, Coefficients &out) const {
    if (options.degree < 2 || options.degree > 5)
      return false;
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
      const double origin = data.left + t * data.span;
      if (!std::isfinite(origin) ||
          std::fabs(origin) > std::numeric_limits<float>::max())
        return false;
      segment.x0 = static_cast<float>(origin);
      for (std::size_t j = 0; j <= degree; ++j) {
        const double value = local[j] / std::pow(data.span, int(j));
        if (!std::isfinite(value) ||
            std::fabs(value) > std::numeric_limits<float>::max())
          return false;
        segment.coeffs[j] = static_cast<float>(value);
      }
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
