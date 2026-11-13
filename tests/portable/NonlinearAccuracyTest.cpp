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
    return 4.0 + 150.0 / (1.0 + std::exp(-(-2.0 + L + .01 * x)));
  case FittingAlgo::Exp5P:
    return 2.0 + 1.2 * std::exp(.7*L + .02*L*L + .002*L*L*L);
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
    std::printf("FAILED: %s status=%d iterations=%u\n",
                name, int(report.status), report.iterations);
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
  std::printf("%s SSE=%.12g MAX_RESPONSE_DIFF=%.12g\n",
              name, sse, maximumDifference);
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
    y[i] = 2 + 3*std::exp(.55*L + .025*L*L - .005*L*L*L);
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
    sse += e*e;
  }
  std::printf("Exp5P_planted SSE=%.12g baseline=%.12g\n",
              sse, double(fit.coefficients().scalars[4]));
  check(sse < 1e-5, "free-baseline Exp5P recovers an exact twelve-point curve");
  check(std::fabs(double(fit.coefficients().scalars[4]) - 2.0) < .1,
        "Exp5P recovers the true baseline instead of fixing the first sample");
}
} // namespace

int main() {
  exactModel(FittingAlgo::Logist3P, "Logist3P_exact");
  exactModel(FittingAlgo::Exp5P, "Exp5P_exact");
  exactModel(FittingAlgo::Logist5P, "Logist5P_exact");
  plantedExp5P();
  if (!failures)
    std::puts("PASS: nonlinear accuracy fixtures");
  return failures ? 1 : 0;
}
