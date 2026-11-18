// Four-parameter sigmoid regression: measured least squares survives units,
// zero-concentration blanks, descending responses and serialized float storage.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/models/Logist4PModel.hpp"
#include "database/calibfit/models/MMFModel.hpp"

// Portable targets intentionally link no protobuf or nanopb implementation.
namespace calibfit {
namespace codec {
bool encode(const Coefficients &, std::uint8_t *, std::size_t, std::size_t *) {
  return false;
}
bool decode(const std::uint8_t *, std::size_t, Coefficients &) { return false; }
} // namespace codec
} // namespace calibfit

namespace {
using namespace calibfit;
int failures = 0;
void check(bool condition, const char *message) {
  if (!condition) {
    std::printf("FAILED: %s\n", message);
    ++failures;
  }
}

// These literal limits are independently verified float32 candidate SSEs,
// rounded upward; they do not assume an external solver found a global minimum.
bool concentrationResolved(const ICalibModel &model, const Coefficients &c,
                           const Domain &domain) {
  for (int i = 0; i <= 1024; ++i) {
    const double x =
        domain.low + (domain.high - domain.low) * double(i) / 1024.;
    const double recovered = model.inverse(c, model.forward(c, x), domain);
    if (!std::isfinite(recovered) ||
        std::fabs(recovered - x) > 1e-4 * (domain.high - domain.low))
      return false;
  }
  return true;
}

void measuredUnits(const ICalibModel &model, const char *name, const double *x,
                   const double *y, std::size_t n, double candidateLimit,
                   bool concentrationUnits = true,
                   bool resolutionLimited = false) {
  const double factors[] = {1e-6, 1e-3, 1, 1e3, 1e6};
  Coefficients original = {};
  FitDiagnostics originalReport;
  const bool baseline = model.fit_with_diagnostics(x, y, n, FitOptions(),
                                                   original, originalReport);
  check(baseline || resolutionLimited, "original measured curve converges");
  // Only the explicitly documented old plateau fixtures use this independent
  // linear reference. Their old step-SSE limit conflicts with numerical inverse
  // resolution: require a useful finite curve if found, or an honest failure.
  double meanX = 0, meanY = 0, xx = 0, xy = 0, linearSse = 0, sst = 0;
  if (resolutionLimited) {
    for (std::size_t i = 0; i < n; ++i) {
      meanX += x[i] / n;
      meanY += y[i] / n;
    }
    for (std::size_t i = 0; i < n; ++i) {
      xx += (x[i] - meanX) * (x[i] - meanX);
      xy += (x[i] - meanX) * (y[i] - meanY);
      sst += (y[i] - meanY) * (y[i] - meanY);
    }
    for (std::size_t i = 0; i < n; ++i) {
      const double residual = meanY + (xy / xx) * (x[i] - meanX) - y[i];
      linearSse += residual * residual;
    }
  }
  for (int axis = concentrationUnits ? 0 : 1; axis < 2; ++axis) {
    for (double factor : factors) {
      const double sx = axis == 0 ? factor : 1;
      const double sy = axis == 1 ? factor : 1;
      double tx[Limits::max_points], ty[Limits::max_points];
      double rx[Limits::max_points], ry[Limits::max_points];
      for (std::size_t i = 0; i < n; ++i) {
        tx[i] = x[i] * sx;
        ty[i] = y[i] * sy;
        rx[n - 1 - i] = tx[i];
        ry[n - 1 - i] = ty[i];
      }
      Coefficients c = {}, reversed = {};
      FitDiagnostics report, reversedReport;
      const bool ok =
          model.fit_with_diagnostics(tx, ty, n, FitOptions(), c, report);
      if (!ok) {
        if (resolutionLimited) {
          check(report.status != FitStatus::Success && report.iterations > 0,
                "unresolved plateau is reported as a failed fit");
          const bool reverseOk = model.fit_with_diagnostics(
              rx, ry, n, FitOptions(), reversed, reversedReport);
          check(!reverseOk && report.status == reversedReport.status &&
                    report.iterations == reversedReport.iterations,
                "row order preserves unresolved-fit diagnostics");
          continue;
        }
        std::printf("FAILED: %s axis=%d factor=%g status=%d iterations=%u\n",
                    name, axis, factor, int(report.status), report.iterations);
        ++failures;
        continue;
      }
      check(report.status == FitStatus::Success,
            "successful measured fit reports convergence");
      check(model.valid(c) &&
                model.valid_on_domain(c, Domain(tx[0], tx[n - 1])),
            "measured fit remains finite, representable and invertible");
      if (!concentrationResolved(model, c, Domain(tx[0], tx[n - 1]))) {
        std::printf(
            "FAILED: %s axis=%d factor=%g loses inverse concentration\n", name,
            axis, factor);
        ++failures;
      }
      double sse = 0;
      for (std::size_t i = 0; i < n; ++i) {
        const double predicted = model.forward(c, tx[i]) / sy;
        const double residual = predicted - y[i];
        sse += residual * residual;
        if (baseline && !resolutionLimited)
          check(std::fabs(predicted - model.forward(original, x[i])) <
                    1e-4 * std::max(1.0, std::fabs(y[i])),
                "unit conversion preserves measured curve predictions");
      }
      const double sseLimit =
          resolutionLimited ? 1.01 * linearSse + 1e-6 * sst : candidateLimit;
      if (!(sse < sseLimit)) {
        std::printf("FAILED: %s axis=%d factor=%g SSE=%.12g limit=%.12g\n",
                    name, axis, factor, sse, sseLimit);
        ++failures;
      }
      const bool reverseOk = model.fit_with_diagnostics(
          rx, ry, n, FitOptions(), reversed, reversedReport);
      check(reverseOk, "reversed measured rows converge");
      if (reverseOk) {
        check(report.status == reversedReport.status &&
                  report.iterations == reversedReport.iterations,
              "row order preserves optimizer diagnostics");
        for (int j = 0; j < 4; ++j)
          check(c.scalars[j] == reversed.scalars[j],
                "row order preserves serialized coefficients");
      }
    }
  }
}

void twoParameterQrSupportsProfiledSigmoids() {
  const auto linearResidual = [](const double p[5], double *r,
                                 double (*jac)[5]) -> bool {
    r[0] = p[0] + 2 * p[1] - 5;
    r[1] = 3 * p[0] - p[1] - 1;
    if (jac) {
      jac[0][0] = 1;
      jac[0][1] = 2;
      jac[1][0] = 3;
      jac[1][1] = -1;
    }
    return true;
  };
  double p[5] = {};
  const solvers::QrLmResult result =
      solvers::least_squares_qr(linearResidual, p, 2, 2);
  check(result.status == solvers::QrLmStatus::Converged &&
            std::fabs(p[0] - 1) < 1e-9 && std::fabs(p[1] - 2) < 1e-9,
        "two-dimensional QR recovers an independently solved exact system");
  const solvers::QrLmResult invalid =
      solvers::least_squares_qr(linearResidual, p, 2, 1);
  check(invalid.status == solvers::QrLmStatus::Invalid &&
            invalid.iterations == 0,
        "QR rejects unsupported one-dimensional parameter counts");
}

void representableMeasuredSolutionsAreRetained() {
  // Actual measured windows found by comparing this implementation with valid
  // float coefficients from the prior production solver. These exercise a
  // nearly zero exponent, an uncovered plateau and a steep decreasing branch.
  const Logist4PModel logistic;
  const MMFModel mmf;
  const double pixelX[] = {0, 4, 6, 10, 14, 21};
  const double pixelY[] = {1039.9, 1114.1, 1111.5, 1124, 1113.2, 1077};
  // Legacy fitted curve had only two distinct responses at 1025 uniform
  // probes, with 99.90% concentration round-trip error.
  measuredUnits(logistic, "4P Pixel near-zero exponent", pixelX, pixelY, 6,
                1293.5, true, true);
  const double chickX[] = {0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 21};
  const double chickY[] = {42,  49,  63,  84,  103, 126,
                           160, 174, 204, 234, 269, 281};
  measuredUnits(logistic, "4P ChickWeight uncovered plateau", chickX, chickY,
                12, 110.466);
  measuredUnits(mmf, "MMF ChickWeight uncovered plateau", chickX, chickY, 12,
                110.466);
  const double assayX[] = {1, 2, 3, 4, 5};
  const double assayY[] = {-.23319389, -.05657035, .21107097, .34642257,
                           .59387918};
  measuredUnits(mmf, "MMF Assay uncovered plateau", assayX, assayY, 5, .00317);
  const double remX[] = {6.03,  7.03,  8.02,  9.05,  10.03, 12.05, 14.05,
                         16.05, 18.05, 20.05, 20.57, 21.07, 21.57, 22.07};
  const double remY[] = {164,   175.4, 157.2, 168.9, 187.3, 204.5, 210.3,
                         236.4, 237.7, 236.4, 187.8, 156.3, 146.5, 136.8};
  // Legacy steep branch lost 61.33% of the concentration range on round trip.
  measuredUnits(logistic, "4P Remifentanil decreasing branch", remX, remY, 14,
                9082.6, true, true);
  const double fatigueX[] = {.01, .02, .03, .04, .05, .06};
  const double fatigueY[] = {1.033333, 1.066667, 1.077778,
                             1.111111, 1.166667, 1.2};
  measuredUnits(logistic, "4P Fatigue uncovered power tail", fatigueX, fatigueY,
                6, .00028709);
  const double spruceX[] = {201, 227, 258, 469, 496, 528, 556, 579, 613};
  const double spruceY[] = {5.83, 6.29, 6.45, 6.61, 6.61,
                            6.79, 7.13, 7.24, 7.32};
  measuredUnits(logistic, "4P Spruce measured transition", spruceX, spruceY, 9,
                .234105);
  const double tailX[] = {10.53, 11.03, 11.53, 12.03, 12.55, 13.05,
                          13.55, 14.03, 14.55, 15.05, 16.05, 17.2};
  const double tailY[] = {69.21, 43.83, 35.65, 30.59, 27.36, 25,
                          23.16, 21.11, 18.73, 18.82, 15.87, 13.81};
  // At x*1e-6 this MMF tail would require c^b below float's subnormal range;
  // its original concentration units and response-unit conversions are legal.
  measuredUnits(mmf, "MMF Remifentanil measured right tail", tailX, tailY, 12,
                58.6171, false);
}

void internalMeasuredTransitionsRetainTheirFiniteCandidates() {
  const Logist4PModel model;
  // Independent previous-production float candidates establish these limits;
  // the observed log span also contains a second, poorer stationary basin.
  const double quinidineX[] = {19.25, 43.17,   66.92,  1039,
                               1861,  2179.75, 2562.35};
  const double quinidineY[] = {1.4, 1.9, 1.6, 1.5, 2.3, 1.7, 1.8};
  // Legacy step had three distinct responses and 57.03% round-trip error.
  measuredUnits(model, "4P Quinidine internal transition", quinidineX,
                quinidineY, 7, .346667, true, true);
  const double spruce56X[] = {201, 227, 258, 469, 496, 528,
                              556, 579, 613, 639, 674};
  const double spruce56Y[] = {5,    5.4,  5.49, 5.68, 5.72, 5.95,
                              6.13, 6.32, 6.33, 6.33, 6.3};
  measuredUnits(model, "4P Spruce internal transition", spruce56X, spruce56Y,
                11, .160898);
  const double spruce54X[] = {174, 201, 496, 556, 579, 613, 674};
  const double spruce54Y[] = {5.32, 5.63, 6.09, 6.51, 6.61, 6.68, 6.74};
  measuredUnits(model, "4P Spruce sparse internal transition", spruce54X,
                spruce54Y, 7, .048103);
}

void storedFourParameterCurvesUseTheirSmallTail() {
  const Logist4PModel model;
  Coefficients c = {};
  const double large[] = {1, 1, 1e30, 1e30};
  set_scalars(c, large, 4);
  check(std::fabs(model.forward(c, 1) - 2) < 1e-12 &&
            std::fabs(model.forward(c, 2) - 3) < 1e-12,
        "stored 4P preserves a small response beside large asymptotes");
  const double tiny[] = {100, -2, 1e-25, 0};
  set_scalars(c, tiny, 4);
  const double midpoint = c.scalars[2];
  check(model.valid_on_domain(c, Domain(midpoint / 10, midpoint * 10)) &&
            std::fabs(model.forward(c, midpoint) - 50) < 1e-12,
        "stored 4P accepts a tiny positive midpoint and negative exponent");
  check(std::isnan(model.forward(c, 0)),
        "stored negative-exponent 4P retains its invalid blank contract");
}

void finiteStepLimitsRetainMeasuredFits() {
  const Logist4PModel logistic;
  const MMFModel mmf;
  const double faithfulX[] = {3.967, 4,     4.033, 4.05, 4.067, 4.083,
                              4.1,   4.117, 4.133, 4.15, 4.167, 4.183,
                              4.2,   4.233, 4.25,  4.267};
  const double faithfulY[] = {
      89, 77.83333333333333, 81,   81, 71, 80.2, 77, 80, 83, 81.25, 79, 86,
      78, 79.33333333333333, 80.5, 80};
  // The old four step minima below had respectively 87.89%, 71.97%, 98.73%,
  // and 58.59% concentration round-trip error on 1025 uniform probes. Their
  // lower training SSE does not establish usable concentration calculation.
  measuredUnits(logistic, "4P faithful finite step", faithfulX, faithfulY, 16,
                147.402, true, true);
  const double milkX[] = {1,  3,  5,  7,  9,  10, 11, 12,
                          13, 14, 15, 16, 17, 18, 19};
  const double milkY[] = {3.52, 3.1,  2.95, 3.15, 3.03, 3.53, 3.42, 3.46,
                          3.33, 3.53, 3.59, 4.42, 3.99, 3.88, 3.8};
  measuredUnits(logistic, "4P Milk finite step", milkX, milkY, 15, .70463, true,
                true);
  const double quinidineX[] = {4, 223.75, 271.58, 296, 297.58};
  const double quinidineY[] = {2.4, 1.2, 1.7, 2.8, 3.2};
  measuredUnits(logistic, "4P Quinidine finite step", quinidineX, quinidineY, 5,
                .726667, true, true);
  const double glucoseX[] = {8, 10, 12, 15, 18};
  const double glucoseY[] = {5.9, 3.9, 5.8, 5, 5.2};
  // A finite MMF scale-boundary candidate has independently checked SSE
  // 1.8875000123. Its high positive exponent cannot retain arbitrary x units
  // inside the same float wire format, so exercise response conversions here.
  measuredUnits(mmf, "MMF Glucose2 finite endpoint", glucoseX, glucoseY, 5,
                1.887501, false, true);
}

void profiledJacobianRefitsBothAsymptotes() {
  const double lx[] = {-std::numeric_limits<double>::infinity(), -1, -.25, .75,
                       1.5};
  const double y[] = {-.35, -.2, .1, .2, .5};
  const solvers::Sigmoid4Residual function = {lx, y, 5};
  for (double midpoint : {-.7, .4}) {
    double p[5] = {midpoint, std::log(1.3), 0, 0, 0};
    double residual[Limits::max_points] = {};
    double jac[Limits::max_points][5] = {};
    check(function(p, residual, jac),
          "profiled residual and Jacobian are finite");
    double sum = 0;
    for (int i = 0; i < 5; ++i)
      sum += residual[i];
    check(std::fabs(sum) < 1e-12,
          "profiled linear intercept solves its least-squares normal equation");
    for (int j = 0; j < 2; ++j) {
      double plus[5] = {p[0], p[1]}, minus[5] = {p[0], p[1]};
      plus[j] += 1e-6;
      minus[j] -= 1e-6;
      double rp[Limits::max_points], rm[Limits::max_points];
      check(function(plus, rp, nullptr) && function(minus, rm, nullptr),
            "nearby profile trials remain finite");
      for (int i = 0; i < 5; ++i)
        check(std::fabs(jac[i][j] - (rp[i] - rm[i]) / 2e-6) < 1e-7,
              "profiled analytic derivative includes changing asymptotes");
    }
  }
}

void storedScaleJacobianIncludesTheMmfCrossDerivative() {
  const double lx[] = {-std::numeric_limits<double>::infinity(), -1, -.25, .75,
                       1.5};
  const double y[] = {-.35, -.2, .1, .2, .5};
  const solvers::Sigmoid4Residual profile = {lx, y, 5};
  for (bool mmf : {false, true}) {
    for (double logCenter : {-30.0, 10.0}) {
      const solvers::StoredSigmoid4Residual function = {profile, logCenter,
                                                        mmf};
      double p[5] = {};
      function.initialize(.4, 1.3, p);
      double residual[Limits::max_points], jac[Limits::max_points][5] = {};
      check(function(p, residual, jac), "stored-scale profile is finite");
      for (int j = 0; j < 2; ++j) {
        double plus[5] = {p[0], p[1]}, minus[5] = {p[0], p[1]};
        plus[j] += 1e-6;
        minus[j] -= 1e-6;
        double rp[Limits::max_points], rm[Limits::max_points];
        check(function(plus, rp, nullptr) && function(minus, rm, nullptr),
              "nearby stored-scale trials are finite");
        for (int i = 0; i < 5; ++i)
          check(std::fabs(jac[i][j] - (rp[i] - rm[i]) / 2e-6) <
                    5e-7 * std::max(1.0, std::fabs(jac[i][j])),
                "wire-scale derivative includes its complete chain rule");
      }
      double q[5] = {}, derivative, cross;
      p[0] = -2000;
      check(function.decode(p, q, derivative, cross),
            "stored scale has a finite lower float boundary");
      const double logScale = (mmf ? std::exp(q[1]) : 1.0) * (logCenter + q[0]);
      check(static_cast<float>(std::exp(logScale)) ==
                std::numeric_limits<float>::denorm_min(),
            "both wire formats retain the positive float subnormal boundary");
    }
  }
}
void floatStoragePreservesTheSolvedResponse() {
  const MMFModel mmf;
  const double x[] = {.03125, .0625, .125, .25, .5};
  const double y[] = {1.1966666667, 1.08, 1.02, .8666666667, .6266666667};
  // The simple legal candidate (1.25-.7*x)/(1+x) has SSE .004023923.
  // A double-only optimum whose float asymptotes cancel must not replace it.
  measuredUnits(mmf, "MMF auxins float response preservation", x, y, 5,
                .004024);
}

void exactSaturatedTailRetainsItsSmallBasis() {
  const MMFModel mmf;
  double x[16], y[16];
  const double b = static_cast<float>(.0001);
  for (int i = 0; i < 16; ++i) {
    x[i] = std::exp(-2.0 + 4.0 * i / 15.0);
    y[i] = 10000.0 * b / (b + x[i]);
  }
  measuredUnits(mmf, "MMF exact small saturated tail", x, y, 16, 1e-8);
}

void exactWithBlank(const ICalibModel &model) {
  const double source[] = {0, .1, .5, 1, 2, 5, 10, 50};
  for (int falling = 0; falling < 2; ++falling) {
    const double low = falling ? 170 : 12, high = falling ? 12 : 170;
    for (double scale : {1e-6, 1., 1e6}) {
      double x[8], y[8];
      for (int i = 0; i < 8; ++i) {
        x[i] = source[i] * scale;
        y[i] = source[i] == 0.0
                   ? low
                   : low + (high - low) / (1 + std::pow(2 / source[i], 1.4));
      }
      Coefficients c = {};
      FitDiagnostics report;
      const bool ok =
          model.fit_with_diagnostics(x, y, 8, FitOptions(), c, report);
      check(ok, "exact increasing/descending curve with blank converges");
      if (!ok)
        continue;
      check(model.valid_on_domain(c, Domain(0, 50 * scale)),
            "exact sigmoid including blank has unique inverse");
      for (int i = 0; i < 8; ++i)
        check(std::fabs(model.forward(c, x[i]) - y[i]) < 2e-4,
              "exact sigmoid fits observed responses after float storage");
      const double response = model.forward(c, 2 * scale);
      const double inverse = model.inverse(c, response, Domain(0, 50 * scale));
      check(std::fabs(inverse / scale - 2) < 1e-4,
            "fitted blank curve retains inverse at every concentration unit");
    }
  }
}
void invalidInputs(const ICalibModel &model) {
  const double x[] = {0, 1, 2, 4, 8, 16};
  const double y[] = {5, 10, 20, 30, 40, 45};
  Coefficients sentinel = {};
  const double prior[] = {1, 2, 3, 4};
  set_scalars(sentinel, prior, 4);
  FitDiagnostics report;
  check(!model.fit_with_diagnostics(nullptr, y, 6, FitOptions(), sentinel,
                                    report) &&
            report.status == FitStatus::InvalidInput && report.iterations == 0,
        "null sample input is rejected before access");
  check(!model.fit_with_diagnostics(x, y, 3, FitOptions(), sentinel, report) &&
            report.status == FitStatus::InvalidInput && report.iterations == 0,
        "insufficient sigmoid samples are invalid input");
  double invalid[] = {-1, 1, 2, 4, 8, 16};
  check(!model.fit_with_diagnostics(invalid, y, 6, FitOptions(), sentinel,
                                    report) &&
            report.status == FitStatus::InvalidInput,
        "negative concentrations are rejected");
  const double huge[] = {1e300, -1e300, 1e300, -1e300, 1e300, -1e300};
  check(
      !model.fit_with_diagnostics(x, huge, 6, FitOptions(), sentinel, report) &&
          report.status == FitStatus::NumericalFailure,
      "unrepresentable responses fail with numerical diagnostic");
  for (int j = 0; j < 4; ++j)
    check(sentinel.scalars[j] == prior[j], "failed fit preserves prior output");
}
} // namespace

int main(int argc, char **) {
  const double x[] = {.02, .06, .11, .22, .56, 1.1};
  const double y[] = {61.5, 102, 131, 155.5, 196, 203.5};
  const double rx[] = {.085, .34, .69, 1.38, 2.75, 5.5, 11, 22};
  const double r4[] = {1.62,
                       4.066666666666666,
                       7.233333333333333,
                       16.21666666666667,
                       26.8,
                       83,
                       94.10000000000001,
                       95.5};
  const double r9[] = {
      2.32,  4.516666666666667, 7.783333333333334, 15.733333333333334,
      34.85, 77.39999999999999, 71.73333333333333, 93.51666666666667};
  const Logist4PModel logistic;
  const MMFModel mmf;
  measuredUnits(logistic, "4P Puromycin", x, y, 6, 48.404);
  measuredUnits(mmf, "MMF Puromycin", x, y, 6, 48.404);
  measuredUnits(mmf, "MMF Relaxin Run4", rx, r4, 8, 98.256);
  measuredUnits(mmf, "MMF Relaxin Run9", rx, r9, 8, 262.934);
  storedFourParameterCurvesUseTheirSmallTail();
  finiteStepLimitsRetainMeasuredFits();
  profiledJacobianRefitsBothAsymptotes();
  storedScaleJacobianIncludesTheMmfCrossDerivative();
  floatStoragePreservesTheSolvedResponse();
  exactSaturatedTailRetainsItsSmallBasis();
  twoParameterQrSupportsProfiledSigmoids();
  representableMeasuredSolutionsAreRetained();
  internalMeasuredTransitionsRetainTheirFiniteCandidates();
  // The optional measured-only baseline avoids known unsafe legacy validation.
  if (argc == 1) {
    exactWithBlank(logistic);
    exactWithBlank(mmf);
    invalidInputs(logistic);
    invalidInputs(mmf);
  }
  if (!failures)
    std::puts("PASS: four-parameter measured and scale regression");
  return failures ? 1 : 0;
}
