#pragma once

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../core/StableMath.hpp"
#include "../solvers/Dense.hpp"
#include "../solvers/SortSamples.hpp"

namespace calibfit {

// y = (a*b + c*x^d) / (b + x^d). Scalars: a, b, c, d.
class MMFModel final : public ICalibModel {
public:
  constexpr MMFModel() {}

  std::size_t min_points(const FitOptions &) const override { return 4; }

  // Gauss-Newton with Levenberg-Marquardt damping.
  bool fit(const double *x, const double *y, std::size_t n,
           const FitOptions &options, Coefficients &out) const override {
    FitDiagnostics diagnostics;
    return fit_with_diagnostics(x, y, n, options, out, diagnostics);
  }

  bool fit_with_diagnostics(const double *x, const double *y, std::size_t n,
                            const FitOptions &, Coefficients &out,
                            FitDiagnostics &diagnostics) const override {
    diagnostics = FitDiagnostics();
    diagnostics.status = FitStatus::InvalidInput;
    if (!x || !y || n < 4 || n > Limits::max_points)
      return false;
    for (std::size_t i = 0; i < n; ++i)
      if (!std::isfinite(x[i]) || !std::isfinite(y[i]) || !(x[i] >= 0.0))
        return false;

    // Sum-of-squares and normal-equation accumulation otherwise depend on
    // table row order. Canonicalize once, including replicated x values, so
    // forward and reverse input reach identical solver states.
    double orderedX[Limits::max_points], orderedY[Limits::max_points];
    solvers::sort_samples(x, y, n, orderedX, orderedY);
    x = orderedX;
    y = orderedY;

    // Blank calibrators join the regression but not the starting point.
    double xmin = DBL_MAX, xmax = -DBL_MAX;
    for (std::size_t i = 0; i < n; ++i) {
      if (x[i] == 0.0)
        continue;
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }
    if (!(xmin < xmax))
      return false;

    // Start from the means of the lowest and highest quarters of the range.
    double ylo = 0.0, yhi = 0.0;
    std::size_t cntlo = 0, cnthi = 0;
    for (std::size_t i = 0; i < n; ++i) {
      if (x[i] == 0.0)
        continue;
      if (x[i] <= xmin + 0.25 * (xmax - xmin)) {
        ylo += y[i];
        ++cntlo;
      }
      if (x[i] >= xmax - 0.25 * (xmax - xmin)) {
        yhi += y[i];
        ++cnthi;
      }
    }
    if (cntlo == 0 || cnthi == 0)
      return false;
    double a = ylo / double(cntlo);
    double c = yhi / double(cnthi);
    if (!std::isfinite(a) || !std::isfinite(c)) {
      diagnostics.status = FitStatus::NumericalFailure;
      return false;
    }

    double sortedX[Limits::max_points];
    std::size_t positive = 0;
    for (std::size_t i = 0; i < n; ++i)
      if (x[i] > 0.0)
        sortedX[positive++] = x[i];
    if (positive < 3)
      return false;
    diagnostics.status = FitStatus::NumericalFailure;
    std::sort(sortedX, sortedX + positive);
    const double xmed = sortedX[positive / 2];

    double d = 1.5;
    double b = std::max(std::pow(xmed, d), 1e-12);

    double lambda = 1e-3;
    const int kMaxIter = 100;
    const double kTolAbs = 1e-10;
    const double kTolRel = 1e-10;

    const auto sse_of = [&](double aa, double bb, double cc,
                            double dd) -> double {
      double sse = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        const double fi = curve(aa, bb, cc, dd, x[i]);
        if (!std::isfinite(fi))
          return std::numeric_limits<double>::infinity();
        const double r = y[i] - fi;
        sse += r * r;
      }
      return sse;
    };

    double sse = sse_of(a, b, c, d);
    if (!std::isfinite(sse))
      return false;
    bool converged = sse < 1e-24;
    diagnostics.status = FitStatus::IterationLimit;
    for (int it = 0; it < kMaxIter && !converged; ++it) {
      diagnostics.iterations = static_cast<unsigned>(it + 1);
      double H[4][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
      double g[4] = {0, 0, 0, 0};

      for (std::size_t i = 0; i < n; ++i) {
        const double xi = x[i], yi = y[i];
        if (xi == 0.0) { // The curve equals a, so only a is affected.
          g[0] += yi - a;
          H[0][0] += 1.0;
          continue;
        }
        const double lnxi = std::log(xi);
        const double t = std::exp(clamp_value(d * lnxi, -50.0, 50.0)); // x^d
        const double den = b + t;
        if (!(den > 0.0))
          continue;

        const double fi = (a * b + c * t) / den;
        const double r = yi - fi;
        const double s = t / den;

        const double dfa = 1.0 - s;
        const double dfc = s;
        const double dfb = (a - c) * (t) / (den * den);
        const double dfd = (c - a) * (b * t * lnxi) / (den * den);

        const double J[4] = {dfa, dfb, dfc, dfd};
        for (int r1 = 0; r1 < 4; ++r1) {
          g[r1] += J[r1] * r;
          for (int c1 = 0; c1 < 4; ++c1)
            H[r1][c1] += J[r1] * J[c1];
        }
      }

      H[0][0] += lambda;
      H[1][1] += lambda;
      H[2][2] += lambda;
      H[3][3] += lambda;

      double dp[4];
      if (!solvers::gauss_jordan<4>(H, g, dp)) {
        diagnostics.status = FitStatus::NumericalFailure;
        break;
      }

      // Backtrack under b > 0 and d > 0; a and c may rise or fall.
      double step = 1.0;
      bool accepted = false;
      bool finiteTrial = false;
      bool numericalTrial = false;
      for (int j = 0; j < 4; ++j)
        numericalTrial = numericalTrial || !std::isfinite(dp[j]);
      double a_new = a, b_new = b, c_new = c, d_new = d, sse_new = sse;
      for (int ls = 0; ls < 12; ++ls) {
        a_new = a + step * dp[0];
        b_new = b + step * dp[1];
        c_new = c + step * dp[2];
        d_new = d + step * dp[3];

        if (!(b_new > 1e-12) || !(d_new > 1e-3)) {
          step *= 0.5;
          continue;
        }
        if (d_new > 10.0)
          d_new = 10.0;

        sse_new = sse_of(a_new, b_new, c_new, d_new);
        finiteTrial = finiteTrial || std::isfinite(sse_new);
        numericalTrial = numericalTrial || !std::isfinite(sse_new);
        if (std::isfinite(sse_new) && sse_new < sse) {
          accepted = true;
          break;
        }
        step *= 0.5;
      }

      if (!accepted) {
        lambda *= 10.0;
        if (lambda > 1e12) {
          diagnostics.status = !finiteTrial && numericalTrial
                                   ? FitStatus::NumericalFailure
                                   : FitStatus::Stalled;
          break;
        }
        continue;
      }

      const double da = std::fabs(a_new - a);
      const double db = std::fabs(b_new - b);
      const double dc = std::fabs(c_new - c);
      const double dd = std::fabs(d_new - d);

      a = a_new;
      b = b_new;
      c = c_new;
      d = d_new;
      sse = sse_new;
      lambda = std::max(1e-12, lambda * 0.3);

      if (sse < 1e-24 ||
          (da <= kTolAbs && db <= kTolAbs && dc <= kTolAbs && dd <= kTolAbs) ||
          (da <= kTolRel * std::max(1.0, std::fabs(a)) &&
           db <= kTolRel * std::max(1.0, std::fabs(b)) &&
           dc <= kTolRel * std::max(1.0, std::fabs(c)) &&
           dd <= kTolRel * std::max(1.0, std::fabs(d)))) {
        converged = true;
        break;
      }
    }

    if (!converged || !(b > 0.0 && d > 0.0) || !std::isfinite(sse))
      return false;
    const double scalars[] = {a, b, c, d};
    set_scalars(out, scalars, 4);
    diagnostics.status = FitStatus::Success;
    return true;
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
    if (domain.valid()) {
      if (!valid_on_domain(p, domain))
        return std::numeric_limits<double>::quiet_NaN();
      const double low = forward(p, domain.low);
      const double high = forward(p, domain.high);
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
    if (!(q > 0.0) || !std::isfinite(q))
      return std::numeric_limits<double>::quiet_NaN();
    const double x = std::exp(std::log(q) / d);
    return std::isfinite(x) && x > 0.0
               ? domain.clamp(x)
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

private:
  static double curve(double a, double b, double c, double d, double x) {
    if (!(x >= 0.0) || !(b > 0.0) || !(d > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0)
      return a;
    const double t = std::exp(clamp_value(d * std::log(x), -50.0, 50.0)); // x^d
    const double den = b + t;
    if (!(den > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    return (a * b + c * t) / den;
  }
};

} // namespace calibfit
