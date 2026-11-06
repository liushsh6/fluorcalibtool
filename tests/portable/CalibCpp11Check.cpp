// Holds the PC side to the C++11 limit as well: every algorithm source builds
// into this target, and including a header here is what covers it. The shared
// core is exercised by CalibPortableTest.
#include "CoefficientCodecChecks.hpp"
#include <cmath>
#include <cstdio>

#include "database/calibfit/iface/CalibEngine.hpp"
#include "database/calibfit/iface/ModelFactory.hpp"
#include "database/calibfit/iface/ModelText.hpp"
#include "database/calibfit/iface/PcModelAdapter.hpp"

bool hillFloatRoundTrip() {
  // Analytic Hill reference: A=140, exponent=2, half saturation=8.
  const double x[] = {0, .5, 1, 2, 5, 8, 10, 20, 40, 80};
  double y[10];
  for (int i = 0; i < 10; ++i)
    y[i] = 140 * x[i] * x[i] / (64 + x[i] * x[i]);
  calibfit::CalibEngine engine;
  if (!engine.fit(calibfit::FittingAlgo::Hill, x, y, 10,
                  calibfit::FitOptions())) {
    std::puts("FAILED: Hill fit");
    return false;
  }
  std::uint8_t bytes[calibfit::Limits::max_proto_bytes];
  std::size_t size = 0;
  if (!engine.save(bytes, sizeof(bytes), &size) || size == 0) {
    std::puts("FAILED: Hill save");
    return false;
  }
  calibfit::CalibEngine restored;
  restored.setDomain(0, 80);
  if (!restored.load(calibfit::FittingAlgo::Hill, bytes, size)) {
    std::puts("FAILED: Hill load");
    return false;
  }
  double residual = 0;
  for (int i = 0; i < 10; ++i) {
    const double error = restored.forward(x[i]) - y[i];
    residual += error * error;
  }
  // Absolute response SSE and concentration error, including float encoding.
  if (!(residual < .1) || std::fabs(restored.inverse(70) - 8) > .03) {
    std::puts("FAILED: Hill float roundtrip residual/inverse");
    return false;
  }
  return true;
}

int main() {
  if (!coefficientCodecChecks()) {
    std::puts("FAILED: coefficient codec metadata");
    return 1;
  }
  if (!hillFloatRoundTrip())
    return 1;
  const double x[] = {1, 2, 4, 8, 16, 32, 64, 128};
  const double y[] = {3, 5, 9, 17, 33, 65, 129, 257};

  calibfit::CalibEngine engine;
  engine.setDomain(1.0, 128.0);
  if (!engine.fit(calibfit::FittingAlgo::Linear, x, y, 8,
                  calibfit::FitOptions()))
    return 1;

  std::uint8_t bytes[calibfit::Limits::max_proto_bytes];
  std::size_t size = 0;
  calibfit::CalibEngine restored;
  restored.setDomain(1.0, 128.0);
  if (!engine.save(bytes, sizeof(bytes), &size) ||
      !restored.load(calibfit::FittingAlgo::Linear, bytes, size) ||
      restored.forward(10.0) != engine.forward(10.0))
    return 1;

  const std::string text = calibfit::model_text(
      restored.algo(), restored.coefficients(), restored.domain());
  std::printf("%s\nPASS\n", text.c_str());
  return text.empty() ? 1 : 0;
}
