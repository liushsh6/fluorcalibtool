// Holds the PC side to the C++11 limit as well: every algorithm source builds
// into this target, and including a header here is what covers it. The shared
// core is exercised by CalibPortableTest.
#include <cstdio>

#include "database/calibfit/iface/CalibEngine.hpp"
#include "database/calibfit/iface/ModelFactory.hpp"
#include "database/calibfit/iface/ModelText.hpp"
#include "database/calibfit/iface/PcModelAdapter.hpp"

int main() {
  const double x[] = {1, 2, 4, 8, 16, 32, 64, 128};
  const double y[] = {3, 5, 9, 17, 33, 65, 129, 257};

  calibfit::CalibEngine engine;
  engine.setDomain(1.0, 128.0);
  if (!engine.fit(calibfit::FittingAlgo::Linear, x, y, 8, calibfit::FitOptions()))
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
