// Independent mathematical fixtures for the three accuracy-refined models.
// No Qt, proto, exceptions, RTTI or heap use by the fitting core.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <limits>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/iface/CalibEngine.hpp"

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
double exact(FittingAlgo algorithm, double x) {
  const double L = std::log(x);
  switch (algorithm) {
  case FittingAlgo::Logist3P:
    return 180.0 / (1.0 + 5.0 * std::exp(-.045 * x));
  case FittingAlgo::Logist5P:
    return 4.0 + 150.0 / std::pow(1.0 + std::pow(x / 20.0, 1.3), .7);
  case FittingAlgo::Exp5P:
    return 2.0 + 1.2 * std::exp(.7 * L + .02 * L * L + .002 * L * L * L);
  default:
    return std::numeric_limits<double>::quiet_NaN();
  }
}
void exactModel(FittingAlgo algo, const char *name) {
  const double x[] = {1, 2, 4, 8, 16, 32, 64, 128};
  double y[8];
  double minimum = std::numeric_limits<double>::infinity();
  double maximum = -minimum;
  for (int i = 0; i < 8; ++i) {
    y[i] = exact(algo, x[i]);
    minimum = std::min(minimum, y[i]);
    maximum = std::max(maximum, y[i]);
  }
  CalibEngine fit;
  FitDiagnostics report;
  const bool accepted = fit.fit(algo, x, y, 8, FitOptions(), &report);
  if (!accepted) {
    std::printf("FAILED: %s status=%d iterations=%u\n", name,
                int(report.status), report.iterations);
    ++failures;
    return;
  }
  double maximumDifference = 0.0, sse = 0.0;
  for (int i = 0; i < 8; ++i) {
    const double predicted = fit.forward(x[i]);
    const double error = predicted - y[i];
    maximumDifference = std::max(maximumDifference, std::fabs(error));
    sse += error * error;
  }
  std::printf("%s SSE=%.12g MAX_RESPONSE_DIFF=%.12g\n", name, sse,
              maximumDifference);
  check(maximumDifference < 1e-4 * (maximum - minimum),
        "noiseless curve must match model at 0.01% of response span");
  const double target = fit.forward(16.0);
  const double recovered = fit.inverse(target);
  check(std::isfinite(recovered) && std::fabs(recovered - 16.0) < .01,
        "fitted curve must invert inside the calibration domain");
}
void plantedExp5P() {
  double x[12], y[12];
  for (int i = 0; i < 12; ++i) {
    x[i] = i + 1;
    const double L = std::log(x[i]);
    y[i] = 2 + 3 * std::exp(.55 * L + .025 * L * L - .005 * L * L * L);
  }
  CalibEngine fit;
  FitDiagnostics report;
  if (!fit.fit(FittingAlgo::Exp5P, x, y, 12, FitOptions(), &report)) {
    std::printf("FAILED: planted Exp5P status=%d iterations=%u\n",
                int(report.status), report.iterations);
    ++failures;
    return;
  }
  double sse = 0.0;
  for (int i = 0; i < 12; ++i) {
    const double e = fit.forward(x[i]) - y[i];
    sse += e * e;
  }
  std::printf("Exp5P_planted SSE=%.12g baseline=%.12g\n", sse,
              double(fit.coefficients().scalars[4]));
  check(sse < 1e-5, "free-baseline Exp5P recovers an exact twelve-point curve");
  check(std::fabs(double(fit.coefficients().scalars[4]) - 2.0) < .1,
        "Exp5P recovers the true baseline instead of fixing the first sample");
}

void originalLogistic3PCurve(const char *name, const double (&x)[8],
                             const double (&y)[8], double upper, double rate,
                             double offset) {
  CalibEngine engine;
  const bool accepted =
      engine.fit(FittingAlgo::Logist3P, x, y, 8, FitOptions());
  check(accepted, "three-parameter original-reference fit succeeds");
  if (!accepted)
    return;
  const double ySpan =
      *std::max_element(y, y + 8) - *std::min_element(y, y + 8);
  double maximum = 0;
  for (unsigned i = 0; i <= 256; ++i) {
    const double at = x[0] + (x[7] - x[0]) * double(i) / 256.0;
    const double expected = upper / (1.0 + std::exp(offset - rate * at));
    maximum =
        std::max(maximum, std::fabs(engine.forward(at) - expected) / ySpan);
  }
  std::printf("%s original-response difference/span=%.12g\n", name, maximum);
  check(maximum < 1e-4, "3P curve agrees with original no-constant Logistic");
}

void measuredLogistic3PCurves() {
  // Saved original model 11 fits, constant term disabled, default tol=0.001.
  const double relaxinX[] = {.085, .34, .69, 1.38, 2.75, 5.5, 11, 22};
  const double relaxinY[] = {
      1.8,  4.916666666666667, 8.433333333333332, 21.28333333333333, 50.5,
      69.5, 86.78333333333335, 104.06666666666666};
  originalLogistic3PCurve("Relaxin Run 2", relaxinX, relaxinY,
                          92.85391219432263, .7493410578393525,
                          2.344856059589903);
  const double dnaseX[] = {.04882812, .1953125, .390625, .78125,
                           1.5625,    3.125,    6.25,    12.5};
  const double dnaseY[] = {.073,  .165,   .2575, .439,
                           .6955, 1.0585, 1.373, 1.7035};
  originalLogistic3PCurve("DNase g1", dnaseX, dnaseY, 1.5610842549122288,
                          .8785359361694455, 1.8878804168201744);
}

void logistic3PPlateauMustRetainConcentration() {
  // Nonmonotone measured Pixel subset. The regularized fit may be rejected;
  // any accepted candidate must still distinguish concentrations numerically.
  const double x[] = {0, 4, 6, 8, 10, 14, 21};
  const double y[] = {1043.9, 1069, 1082.5, 1077.7, 1073.5, 1076.4, 1053.8};
  CalibEngine engine;
  FitDiagnostics report;
  if (!engine.fit(FittingAlgo::Logist3P, x, y, 7, FitOptions(), &report)) {
    check(report.status == FitStatus::NonInvertible,
          "converged plateau is diagnosed as unidentifiable");
    return;
  }
  double maxError = 0;
  for (int i = 0; i <= 1024; ++i) {
    const double at = 21.0 * i / 1024.0;
    const double recovered = engine.inverse(engine.forward(at));
    maxError = std::max(maxError, std::fabs(recovered - at));
  }
  check(maxError <= 1e-4 * 21, "accepted 3P fallback preserves concentration");
}
void exp5PRecoverableMonotoneMeasuredCase() {
  // Orange Tree 1 measured ages/circumferences from pinned Rdatasets.
  // An unconstrained 5P solution can have an amplitude smaller than float32,
  // while a monotone, representable log-quadratic subfamily fits well.
  const double x[] = {118, 484, 664, 1004, 1231, 1372, 1582};
  const double y[] = {30, 58, 87, 115, 120, 142, 145};
  CalibEngine fit;
  FitDiagnostics report;
  const bool ok = fit.fit(FittingAlgo::Exp5P, x, y, 7, FitOptions(), &report);
  check(ok, "Exp5P recovers a representable monotone measured curve");
  if (!ok) {
    std::printf("Exp5P Orange status=%d iterations=%u\n", int(report.status),
                report.iterations);
    return;
  }
  double sse = 0;
  for (int i = 0; i < 7; ++i) {
    const double predicted = fit.forward(x[i]);
    const double error = predicted - y[i];
    sse += error * error;
    check(std::isfinite(predicted), "Orange Exp5P finite predictions");
  }
  std::printf("Exp5P Orange original SSE=%.12g\n", sse);
  check(sse < 180.0, "Orange Exp5P improves within the tested model family");
  const double recovered = fit.inverse(fit.forward(1004));
  check(std::isfinite(recovered) && std::fabs(recovered - 1004.0) < .02,
        "Orange Exp5P retains an unambiguous inverse");
}

} // namespace

int main() {
  measuredLogistic3PCurves();
  logistic3PPlateauMustRetainConcentration();
  exactModel(FittingAlgo::Logist3P, "Logist3P_exact");
  exactModel(FittingAlgo::Exp5P, "Exp5P_exact");
  exactModel(FittingAlgo::Logist5P, "Logist5P_exact");
  plantedExp5P();
  exp5PRecoverableMonotoneMeasuredCase();
  if (!failures)
    std::puts("PASS: nonlinear accuracy fixtures");
  return failures ? 1 : 0;
}
