#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../core/StableMath.hpp"
#include "../solvers/LeastSquaresQR.hpp"
#include "../solvers/Piecewise.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/SortSamples.hpp"

namespace calibfit {

// y = e + a*exp(b*L + c*L^2 + d*L^3), L = ln(x). Scalars: a, b, c, d, e.
class Exp5PModel final : public ICalibModel {
public:
  constexpr Exp5PModel() {}

  std::size_t min_points(const FitOptions &) const override { return 5; }

  // Jointly optimize all five parameters against untransformed response SSE.
  // Solve in the centered log-concentration basis for conditioning; convert to
  // the original five scalar coefficients only when publishing a fit.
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
    if (!x || !y || n < 5 || n > Limits::max_points)
      return false;
    double X[Limits::max_points] = {}, Y[Limits::max_points] = {};
    solvers::sort_samples(x, y, n, X, Y);
    double ymin = std::numeric_limits<double>::infinity(), scale = 1e-12;
    double lmin = std::numeric_limits<double>::infinity(), lmax = -lmin;
    std::size_t positiveCount = 0;
    for (std::size_t i = 0; i < n; ++i) {
      if (!std::isfinite(X[i]) || !std::isfinite(Y[i]) || X[i] < 0 ||
          (i && !(X[i] > X[i - 1])))
        return false;
      ymin = std::min(ymin, Y[i]);
      scale = std::max(scale, std::fabs(Y[i]));
      if (X[i] > 0) {
        lmin = std::min(lmin, std::log(X[i]));
        lmax = std::max(lmax, std::log(X[i]));
        ++positiveCount;
      }
    }
    if (positiveCount < 4 || !(lmax > lmin))
      return false;
    const double mid = (lmin + lmax) / 2.0;
    const double half = (lmax - lmin) / 2.0;
    const bool nonnegative = ymin >= 0;
    const Residual evaluator = {X, Y, n, mid, half, scale, ymin, nonnegative};
    const double fractions[] = {0.005, 0.25, 0.7, 0.95};
    double best[5] = {};
    double bestSSE = std::numeric_limits<double>::infinity();
    bool found = false;
    diagnostics.status = FitStatus::NumericalFailure;
    for (unsigned seed = 0; seed < 4; ++seed) {
      const double f = fractions[seed];
      const double baseline = nonnegative ? ymin * f :
                                 ymin - scale * (0.05 + f);
      solvers::Design design{};
      std::array<double, solvers::MaxPoint> logY{};
      std::size_t rows = 0;
      for (std::size_t i = 0; i < n; ++i) {
        if (X[i] == 0) continue;
        if (!(Y[i] > baseline)) break;
        const double t = (std::log(X[i]) - mid) / half;
        design[rows][0] = 1;
        design[rows][1] = t;
        design[rows][2] = t * t;
        design[rows][3] = t * t * t;
        logY[rows++] = std::log(Y[i] - baseline);
      }
      if (rows != positiveCount)
        continue;
      std::array<double, solvers::MaxDimension> coeff{};
      if (!solvers::least_squares_inplace(design, logY, rows, 4, coeff))
        continue;
      double p[5] = {coeff[0], coeff[1], coeff[2], coeff[3],
                     nonnegative ? std::log(f / (1.0 - f))
                                 : std::log(scale * (0.05 + f))};
      const solvers::QrLmResult result =
          solvers::least_squares_qr(evaluator, p, n, 5);
      diagnostics.iterations += result.iterations;
      if (result.status == solvers::QrLmStatus::MaxIterations)
        diagnostics.status = FitStatus::IterationLimit;
      else if (result.status == solvers::QrLmStatus::NoProgress &&
               diagnostics.status != FitStatus::IterationLimit)
        diagnostics.status = FitStatus::Stalled;
      if (result.status != solvers::QrLmStatus::Converged)
        continue;
      double values[5];
      if (!to_wire(p, mid, half, ymin, nonnegative, values))
        continue;
      Coefficients candidate{};
      set_scalars(candidate, values, 5);
      if (!valid_on_domain(candidate, Domain(X[0], X[n - 1])))
        continue;
      // The published coefficients are float32. In particular a subnormal
      // amplitude can make their response error much larger than the solver's
      // double-precision cost, so rank and check the actual stored curve.
      double cost = 0;
      for (std::size_t i = 0; i < n; ++i) {
        const double err = (forward(candidate, X[i]) - Y[i]) / scale;
        cost += err * err;
      }
      if (std::isfinite(cost) && cost < bestSSE) {
        bestSSE = cost;
        std::copy(values, values + 5, best);
        found = true;
      }
      if (bestSSE < 1e-24) break;
    }
    // The full centered cubic has a weak extrapolation direction: a small
    // change over the measured interval can move its value at ln(x)=0 by
    // hundreds of log units. Its unconstrained minimum can therefore lose
    // the amplitude when converted to float32. Search four-dimensional
    // slices with a fixed, normally representable amplitude as well. Each
    // slice still optimizes the three shape terms and the free baseline
    // against raw response SSE; no observations or fitted values are clipped.
    if (bestSSE > 1e-12 && X[0] > 0 && ymin > 0) {
      const double ratio = mid / half;
      const double ratio2 = ratio * ratio, ratio3 = ratio2 * ratio;
      const double logMin = std::log(double(std::numeric_limits<float>::min()));
      const double logMax = std::log(double(std::numeric_limits<float>::max()));
      const double baselineFractions[] = {0.25, 0.95};
      for (unsigned amplitudeSeed = 0; amplitudeSeed < 5; ++amplitudeSeed) {
        const double logAmplitude =
            logMin + (logMax - logMin) * (double(amplitudeSeed) / 4.0);
        const FixedAmplitudeResidual profile = {evaluator, logAmplitude, ratio};
        for (double f : baselineFractions) {
          const double baseline = ymin * f;
          solvers::Design design{};
          std::array<double, solvers::MaxPoint> logY{};
          for (std::size_t i = 0; i < n; ++i) {
            const double t = (std::log(X[i]) - mid) / half;
            design[i][0] = t + ratio;
            design[i][1] = t * t - ratio2;
            design[i][2] = t * t * t + ratio3;
            logY[i] = std::log(Y[i] - baseline) - logAmplitude;
          }
          std::array<double, solvers::MaxDimension> coeff{};
          if (!solvers::least_squares_inplace(design, logY, n, 3, coeff))
            continue;
          double p[5] = {coeff[0], coeff[1], coeff[2],
                         std::log(f / (1.0 - f)), 0.0};
          const solvers::QrLmResult result =
              solvers::least_squares_qr(profile, p, n, 4);
          diagnostics.iterations += result.iterations;
          if (result.status != solvers::QrLmStatus::Converged)
            continue;
          double centered[5], values[5];
          profile.expand(p, centered);
          if (!to_wire(centered, mid, half, ymin, nonnegative, values))
            continue;
          Coefficients stored{};
          set_scalars(stored, values, 5);
          if (!(stored.scalars[0] > 0) ||
              !valid_on_domain(stored, Domain(X[0], X[n - 1])))
            continue;
          double cost = 0;
          for (std::size_t i = 0; i < n; ++i) {
            const double error = (forward(stored, X[i]) - Y[i]) / scale;
            cost += error * error;
          }
          if (std::isfinite(cost) && cost < bestSSE) {
            bestSSE = cost;
            std::copy(values, values + 5, best);
            found = true;
          }
        }
      }
    }
    // A cubic in ln(x) may have its best unconstrained minimum outside the
    // float32 wire representation (the global amplitude 'a' underflows) or
    // its fitted derivative may reverse direction near an endpoint. In this
    // case, a deterministic monotone log-quadratic *subfamily* of the same
    // Exp5P equation (d=0) may provide a representable solution.
    //
    // Compare these legal candidates with the full five-parameter fits by
    // stored response SSE as well: a converged cubic can be a poorer local
    // minimum and must not suppress a better representable subfamily curve.
    if (bestSSE >= 1e-24 && X[0] > 0 && ymin > 0) {
      const double fractions[] = {0.97, 0.95, 0.93, 0.90, 0.75, 0.50, 0.25};
      double mean = 0;
      for (std::size_t i = 0; i < n; ++i)
        mean += Y[i] / double(n);
      double nullCost = 0;
      for (std::size_t i = 0; i < n; ++i) {
        const double err = (Y[i] - mean) / scale;
        nullCost += err * err;
      }
      for (double f : fractions) {
        const double baseline = ymin * f;
        solvers::Design design{};
        std::array<double, solvers::MaxPoint> logY{};
        for (std::size_t i = 0; i < n; ++i) {
          if (!(Y[i] > baseline))
            break;
          const double t = (std::log(X[i]) - mid) / half;
          design[i][0] = 1;
          design[i][1] = t;
          design[i][2] = t * t;
          logY[i] = std::log(Y[i] - baseline);
        }
        // All samples are positive and baseline < minimum positive response.
        std::array<double, solvers::MaxDimension> q{};
        if (!solvers::least_squares_inplace(design, logY, n, 3, q))
          continue;
        const double c = q[2] / (half * half);
        const double b = q[1] / half - 2 * mid * c;
        const double loga =
            q[0] - mid * q[1] / half + mid * mid * c;
        const double values[] = {std::exp(loga), b, c, 0.0, baseline};
        if (!representable(values))
          continue;
        Coefficients stored{};
        set_scalars(stored, values, 5);
        if (!(stored.scalars[0] > 0) ||
            !valid_on_domain(stored, Domain(X[0], X[n - 1])))
          continue;
        double cost = 0;
        for (std::size_t i = 0; i < n; ++i) {
          const double err = (forward(stored, X[i]) - Y[i]) / scale;
          cost += err * err;
        }
        if (std::isfinite(cost) && cost < nullCost && cost < bestSSE) {
          bestSSE = cost;
          for (int j = 0; j < 5; ++j)
            best[j] = values[j];
          found = true;
        }
      }
    }
    if (!found)
      return false;
    set_scalars(out, best, 5);
    diagnostics.status = FitStatus::Success;
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2],
                 d = p.scalars[3], e = p.scalars[4];
    if (x == 0.0)
      return e; // The blank is the fixed baseline.
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const double L = std::log(x);
    return e + a * std::exp(b * L + c * L * L + d * L * L * L);
  }

  double inverse(const Coefficients &p, double y,
                 const Domain &d) const override {
    if (!std::isfinite(y) || !valid_on_domain(p, d))
      return std::numeric_limits<double>::quiet_NaN();
    if (d.low == d.high)
      return d.low;
    const double lowResponse = forward(p, d.low);
    const double highResponse = forward(p, d.high);
    const bool increasing = highResponse > lowResponse;
    if ((increasing && y <= lowResponse) || (!increasing && y >= lowResponse))
      return d.low;
    if ((increasing && y >= highResponse) || (!increasing && y <= highResponse))
      return d.high;
    return solvers::bisect(
        [this, &p](double value) { return forward(p, value); }, y, d.low,
        d.high, increasing ? 1 : -1);
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 5);
  }

  bool valid_on_domain(const Coefficients &p,
                       const Domain &domain) const override {
    if (!ICalibModel::valid_on_domain(p, domain) || domain.low < 0.0 ||
        p.scalars[0] == 0.0f)
      return false;
    if (domain.low == domain.high)
      return true;
    const double b = p.scalars[1], c = p.scalars[2], d = p.scalars[3];
    const double high = std::log(domain.high);
    const auto slope = [b, c, d](double L) {
      return b + L * (2.0 * c + 3.0 * d * L);
    };
    if (domain.low == 0.0) {
      // The explicit blank e is continuous exactly when the log polynomial
      // tends to minus infinity as L tends to minus infinity.
      if (!(d > 0.0 || (d == 0.0 && c < 0.0) ||
            (d == 0.0 && c == 0.0 && b > 0.0)))
        return false;
      double minimum = slope(high);
      // On the half-line the derivative is positive near minus infinity.
      // Its only possible interior minimum is the quadratic's vertex.
      if (d > 0.0) {
        const double vertex = -c / (3.0 * d);
        if (vertex < high)
          minimum = std::min(minimum, slope(vertex));
      }
      return std::isfinite(minimum) && minimum >= 0.0;
    }
    const double low = std::log(domain.low);
    const double left = slope(low), right = slope(high);
    double minimum = std::min(left, right), maximum = std::max(left, right);
    if (d != 0.0) {
      const double vertex = -c / (3.0 * d);
      if (vertex > low && vertex < high) {
        const double value = slope(vertex);
        minimum = std::min(minimum, value);
        maximum = std::max(maximum, value);
      }
    }
    return std::isfinite(minimum) && std::isfinite(maximum) &&
           ((minimum >= 0.0 && maximum > 0.0) ||
            (maximum <= 0.0 && minimum < 0.0));
  }

private:
  // Check before narrowing: out-of-range double-to-float conversions are not
  // a portable way to detect coefficients that the wire format cannot store.
  static bool representable(const double values[5]) {
    for (int i = 0; i < 5; ++i)
      if (!std::isfinite(values[i]) ||
          std::fabs(values[i]) > double(std::numeric_limits<float>::max()))
        return false;
    return true;
  }

  // p0..p3 are the cubic's coefficients in t=(ln(x)-mid)/half.
  // p4 parameterizes the free baseline without violating y-e>0 seeds.
  static bool to_wire(const double p[5], double mid, double half, double ymin,
                      bool nonnegative, double out[5]) {
    // The residual callback permits |p4|<=80. Near a baseline bound the
    // logistic coordinate may legitimately cross 45 while its represented
    // baseline stays finite and feasible; publishing must accept the same
    // parameter domain as optimization.
    if (!(half > 0) || !std::isfinite(p[4]) || std::fabs(p[4]) > 80)
      return false;
    const double q3 = p[3] / (half * half * half);
    const double q2 = p[2] / (half * half);
    const double q1 = p[1] / half;
    out[3] = q3;
    out[2] = q2 - 3 * mid * q3;
    out[1] = q1 - 2 * mid * q2 + 3 * mid * mid * q3;
    const double loga = p[0] - mid * q1 + mid * mid * q2 -
                        mid * mid * mid * q3;
    out[0] = std::exp(loga);
    out[4] = nonnegative ? ymin * logistic_fraction(-p[4]) :
                           ymin - std::exp(p[4]);
    return out[0] > 0 && representable(out);
  }
  struct Residual {
    const double *x, *y;
    std::size_t n;
    double mid, half, scale, ymin;
    bool nonnegative;
    bool operator()(const double p[5], double *r, double (*jac)[5]) const {
      for (int k = 0; k < 5; ++k)
        if (!std::isfinite(p[k]) || std::fabs(p[k]) > 80)
          return false;
      const double s = logistic_fraction(-p[4]);
      const double e = nonnegative ? ymin * s : ymin - std::exp(p[4]);
      const double de = nonnegative ? ymin * s * (1.0 - s) : -std::exp(p[4]);
      for (std::size_t i = 0; i < n; ++i) {
        const double t = x[i] > 0 ? (std::log(x[i]) - mid) / half : 0;
        const double t2 = t * t;
        const double exponent = p[0]+p[1]*t+p[2]*t2+p[3]*t2*t;
        if (x[i] > 0 && std::fabs(exponent) > 80)
          return false;
        const double expValue = x[i] > 0 ? std::exp(exponent) : 0.0;
        r[i] = (e + expValue - y[i]) / scale;
        if (!std::isfinite(r[i])) return false;
        if (jac) {
          jac[i][0] = expValue / scale;
          jac[i][1] = expValue * t / scale;
          jac[i][2] = expValue * t2 / scale;
          jac[i][3] = expValue * t2 * t / scale;
          jac[i][4] = de / scale;
        }
      }
      return true;
    }
  };

  struct FixedAmplitudeResidual {
    const Residual &full;
    double logAmplitude, ratio;

    void expand(const double p[5], double centered[5]) const {
      const double ratio2 = ratio * ratio;
      centered[0] = logAmplitude + ratio * p[0] - ratio2 * p[1] +
                    ratio2 * ratio * p[2];
      centered[1] = p[0];
      centered[2] = p[1];
      centered[3] = p[2];
      centered[4] = p[3];
    }

    bool operator()(const double p[5], double *residual,
                    double (*jac)[5]) const {
      double centered[5];
      expand(p, centered);
      if (!jac)
        return full(centered, residual, nullptr);
      double fullJacobian[Limits::max_points][5] = {};
      if (!full(centered, residual, fullJacobian))
        return false;
      const double ratio2 = ratio * ratio;
      for (std::size_t i = 0; i < full.n; ++i) {
        jac[i][0] = fullJacobian[i][1] + ratio * fullJacobian[i][0];
        jac[i][1] = fullJacobian[i][2] - ratio2 * fullJacobian[i][0];
        jac[i][2] = fullJacobian[i][3] + ratio2 * ratio * fullJacobian[i][0];
        jac[i][3] = fullJacobian[i][4];
        jac[i][4] = 0.0;
      }
      return true;
    }
  };

};

} // namespace calibfit
