#pragma once

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/ConcentrationResolution.hpp"
#include "../solvers/Elisa5Fit.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/LeastSquaresQR.hpp"
#include "../solvers/SortSamples.hpp"

namespace calibfit {

// Standard asymmetric 5PL / Richards curve (ELISACalc Logis3):
// y = D + (A-D)/(1+(x/C)^B)^E. Scalars: A, B, C, D, E.
class Logist5PModel final : public ICalibModel {
public:
  constexpr Logist5PModel() {}

  std::size_t min_points(const FitOptions &) const override { return 5; }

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
    double sx[Limits::max_points], sy[Limits::max_points];
    solvers::sort_samples(x, y, n, sx, sy);
    double ymin = std::numeric_limits<double>::infinity(), ymax = -ymin;
    double minPositive = ymin;
    for (std::size_t i = 0; i < n; ++i) {
      if (!std::isfinite(sx[i]) || !std::isfinite(sy[i]) || sx[i] < 0 ||
          (i && !(sx[i] > sx[i - 1])))
        return false;
      ymin = std::min(ymin, sy[i]);
      ymax = std::max(ymax, sy[i]);
      if (sx[i] > 0)
        minPositive = std::min(minPositive, sx[i]);
    }
    const double span = ymax - ymin;
    if (!(span > 0) || !std::isfinite(span) || !std::isfinite(minPositive) ||
        !(minPositive < sx[n - 1]))
      return false;
    const Domain domain(sx[0], sx[n - 1]);
    Coefficients standardCandidate = {};
    bool hasStandardCandidate = false;
    double standardCost = std::numeric_limits<double>::infinity();
    // Execute the standard software's default numerical path first. Its
    // stopping point is part of the reference behavior; a slightly lower SSE
    // from another optimizer need not give the same concentration curve.
    // The original treats all positive x<1e-7 as zero. Preserve continuous
    // concentration units by using the normalized solver on that domain.
    if (minPositive >= 1e-7) {
      solvers::Elisa5Fit standardSolver;
      const solvers::Elisa5Result standard = standardSolver.solve(sx, sy, n);
      diagnostics.iterations = standard.iterations;
      if (standard.status == 0) {
        bool representable = true;
        for (double value : standard.parameters)
          representable = representable && std::isfinite(value) &&
                          std::fabs(value) <= double(FLT_MAX);
        if (representable) {
          Coefficients candidate = {};
          set_scalars(candidate, standard.parameters, 5);
          if (solvers::resolves_concentration(*this, candidate, domain, sx,
                                              n)) {
            standardCost = 0;
            for (std::size_t i = 0; i < n; ++i) {
              const double error = (forward(candidate, sx[i]) - sy[i]) / span;
              standardCost += error * error;
            }
            standardCandidate = candidate;
            hasStandardCandidate = std::isfinite(standardCost);
          }
        }
      }
    }
    const double logCenter = .5 * (std::log(minPositive) + std::log(sx[n - 1]));
    double logX[Limits::max_points], response[Limits::max_points];
    for (std::size_t i = 0; i < n; ++i) {
      logX[i] = sx[i] > 0 ? std::log(sx[i]) - logCenter
                          : -std::numeric_limits<double>::infinity();
      response[i] = (sy[i] - ymin) / span;
    }

    const double centers[] = {0.0, -.5, .5};
    const double slopes[] = {.5, 1.5, 3.0};
    const double shapes[] = {.25, 1.0, 4.0};
    const double logWidth = std::log(sx[n - 1]) - std::log(minPositive);
    double bestCost = std::numeric_limits<double>::infinity();
    Coefficients best = {};
    bool found = false, unresolved = false;
    diagnostics.status = FitStatus::NumericalFailure;
    for (int sign = 1; sign >= -1; sign -= 2) {
      const Profile profile = {logX, response, n, logCenter, double(sign)};
      for (double center : centers)
        for (double slope : slopes)
          for (double shape : shapes) {
            double p[5] = {center * logWidth, std::log(slope), std::log(shape),
                           0, 0};
            const solvers::QrLmResult result =
                solvers::least_squares_qr(profile, p, n, 3, 300);
            diagnostics.iterations += result.iterations;
            if (result.status == solvers::QrLmStatus::MaxIterations)
              diagnostics.status = FitStatus::IterationLimit;
            else if (result.status == solvers::QrLmStatus::NoProgress &&
                     diagnostics.status != FitStatus::IterationLimit)
              diagnostics.status = FitStatus::Stalled;
            if (result.status != solvers::QrLmStatus::Converged)
              continue;
            double asymptotes[2];
            if (!profile.evaluate(p, nullptr, nullptr, asymptotes))
              continue;
            const double values[] = {
                ymin + span * asymptotes[0], sign * std::exp(p[1]),
                std::exp(logCenter + p[0]), ymin + span * asymptotes[1],
                std::exp(p[2])};
            bool representable = true;
            for (double value : values)
              representable = representable && std::isfinite(value) &&
                              std::fabs(value) <= double(FLT_MAX);
            if (!representable)
              continue;
            Coefficients candidate = {};
            set_scalars(candidate, values, 5);
            if (!solvers::resolves_concentration(*this, candidate, domain, sx,
                                                 n)) {
              unresolved = true;
              continue;
            }
            double storedCost = 0;
            for (std::size_t i = 0; i < n; ++i) {
              const double error = (forward(candidate, sx[i]) - sy[i]) / span;
              storedCost += error * error;
            }
            if (std::isfinite(storedCost) && storedCost < bestCost) {
              bestCost = storedCost;
              best = candidate;
              found = true;
            }
          }
    }
    // The original 0.001 parameter stop can leave visible response error on
    // noiseless members of this very formula. Retain a float-precision exact
    // solution when available; noisy measured curves keep the standard path,
    // rather than switching to another curve for a marginal SSE reduction.
    const double floatTolerance = 64.0 * std::numeric_limits<float>::epsilon();
    const double roundingCost = double(n) * floatTolerance * floatTolerance;
    if (hasStandardCandidate &&
        (!found || bestCost > roundingCost || standardCost <= roundingCost)) {
      out = standardCandidate;
      diagnostics.status = FitStatus::Success;
      return true;
    }
    if (!found) {
      if (unresolved)
        diagnostics.status = FitStatus::NonInvertible;
      return false;
    }
    out = best;
    diagnostics.status = FitStatus::Success;
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    if (!valid(p) || !(x >= 0.0) || !std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2],
                 d = p.scalars[3], e = p.scalars[4];
    if (x == 0.0)
      return b > 0.0 ? a : d;
    const double z = b * (std::log(x) - std::log(c));
    const double power = e * softplus(z);
    const double fraction = std::exp(-power);
    // The complementary tail avoids subtracting a nearly-unit fraction.
    return fraction > .5 ? a + (d - a) * (-std::expm1(-power))
                         : d + (a - d) * fraction;
  }

  double inverse(const Coefficients &p, double y,
                 const Domain &domain) const override {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (!valid(p) || !std::isfinite(y) ||
        (domain.valid() && !valid_on_domain(p, domain)))
      return nan;
    if (domain.valid()) {
      double endpoint;
      if (solvers::inverse_endpoint(
              [this, &p](double x) { return forward(p, x); }, y, domain,
              endpoint))
        return endpoint;
      return solvers::invert([this, &p](double x) { return forward(p, x); }, y,
                             domain.low, domain.high);
    }
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2],
                 d = p.scalars[3], e = p.scalars[4];
    const double fraction = (y - d) / (a - d);
    if (!(fraction > 0 && fraction < 1))
      return nan;
    const double q = -std::log(fraction) / e;
    const double z =
        q > 40 ? q + std::log1p(-std::exp(-q)) : std::log(std::expm1(q));
    const double x = std::exp(std::log(c) + z / b);
    return std::isfinite(x) && x >= 0 ? x : nan;
  }

  bool valid(const Coefficients &p) const override {
    return scalars_valid(p, 5) && p.scalars[1] != 0 && p.scalars[2] > 0 &&
           p.scalars[4] > 0 && p.scalars[0] != p.scalars[3];
  }

  bool valid_on_domain(const Coefficients &p,
                       const Domain &domain) const override {
    return domain.low >= 0 && ICalibModel::valid_on_domain(p, domain);
  }

private:
  static double softplus(double z) {
    return std::max(z, 0.0) + std::log1p(std::exp(-std::fabs(z)));
  }

  // Profile out A and D at each trial. Differentiate the refitted linear
  // coefficients too, so QR receives the Jacobian of the actual residual.
  struct Profile {
    const double *logX, *y;
    std::size_t n;
    double logCenter, sign;

    bool evaluate(const double p[5], double *residual, double (*jac)[5],
                  double *asymptotes = nullptr) const {
      if (!std::isfinite(p[0]) || !std::isfinite(p[1]) ||
          !std::isfinite(p[2]) || std::fabs(p[1]) > 7 || std::fabs(p[2]) > 9 ||
          logCenter + p[0] <
              std::log(double(std::numeric_limits<float>::denorm_min())) ||
          logCenter + p[0] > std::log(double(FLT_MAX)))
        return false;
      const double b = sign * std::exp(p[1]), e = std::exp(p[2]);
      const double centralPower = e * softplus(-b * p[0]);
      const bool complement = centralPower < std::log(2.0);
      double h[Limits::max_points], dh[Limits::max_points][3];
      double meanH = 0, meanY = 0, meanD[3] = {};
      for (std::size_t i = 0; i < n; ++i) {
        double g, derivatives[3] = {};
        if (std::isfinite(logX[i])) {
          const double z = b * (logX[i] - p[0]), l = softplus(z), power = e * l;
          g = std::exp(-power);
          h[i] = complement ? -std::expm1(-power) : g;
          const double sigmoid = z >= 0 ? 1.0 / (1.0 + std::exp(-z))
                                        : std::exp(z) / (1.0 + std::exp(z));
          const double direction = complement ? -1.0 : 1.0;
          derivatives[0] = direction * e * b * sigmoid * g;
          derivatives[1] = direction * -e * z * sigmoid * g;
          derivatives[2] = direction * -power * g;
        } else {
          g = b > 0 ? 1.0 : 0.0;
          h[i] = complement ? 1.0 - g : g;
        }
        meanH += h[i] / double(n);
        meanY += y[i] / double(n);
        for (int j = 0; j < 3; ++j) {
          dh[i][j] = derivatives[j];
          meanD[j] += derivatives[j] / double(n);
        }
      }
      double variance = 0, covariance = 0, dv[3] = {}, dc[3] = {};
      for (std::size_t i = 0; i < n; ++i) {
        const double centered = h[i] - meanH;
        variance += centered * centered;
        covariance += centered * (y[i] - meanY);
        for (int j = 0; j < 3; ++j) {
          const double derivative = dh[i][j] - meanD[j];
          dv[j] += 2 * centered * derivative;
          dc[j] += (y[i] - meanY) * derivative;
        }
      }
      if (!(variance > 0) || !std::isfinite(variance))
        return false;
      const double amplitude = covariance / variance;
      if (!std::isfinite(amplitude))
        return false;
      if (asymptotes) {
        asymptotes[complement ? 0 : 1] = meanY - amplitude * meanH;
        asymptotes[complement ? 1 : 0] = meanY + amplitude * (1.0 - meanH);
      }
      double da[3];
      for (int j = 0; j < 3; ++j)
        da[j] = (dc[j] - amplitude * dv[j]) / variance;
      for (std::size_t i = 0; i < n; ++i) {
        const double r = meanY + amplitude * (h[i] - meanH) - y[i];
        if (!std::isfinite(r))
          return false;
        if (residual)
          residual[i] = r;
        if (jac)
          for (int j = 0; j < 3; ++j) {
            jac[i][j] =
                da[j] * (h[i] - meanH) + amplitude * (dh[i][j] - meanD[j]);
            if (!std::isfinite(jac[i][j]))
              return false;
          }
      }
      return true;
    }
    bool operator()(const double p[5], double *r, double (*jac)[5]) const {
      return evaluate(p, r, jac);
    }
  };
};

} // namespace calibfit
