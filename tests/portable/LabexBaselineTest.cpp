#include "database/calibfit/fluor/LabexBaseline.hpp"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

using labex_baseline::Method;
using labex_baseline::Status;
using labex_baseline::calculate;

static void require(bool value) {
  if (!value)
    std::abort();
}

int main() {
  std::vector<uint16_t> samples(600, 100);
  for (int d = -4; d <= 4; ++d)
    samples[100 + d] += uint16_t((5 - std::abs(d)) * 20);

  const auto nine = calculate(samples.data(), samples.size(), 40, 160,
                              60, Method::LinearFit);
  const auto thirteen = calculate(samples.data(), samples.size(), 40, 160,
                                  60, Method::SideMean);
  require(nine.ok() && thirteen.ok());
  require(nine.peakIndex == 100 && thirteen.peakIndex == 100);
  require(nine.right - nine.left + 1 == 24); // trunc(60 * 0.4)
  require(thirteen.right - thirteen.left + 1 == 60);
  require(nine.netSamples.size() == 24);
  require(thirteen.netSamples.size() == 60);
  require(std::fabs(nine.slope) < 1e-9);
  require(std::fabs(nine.intercept - 100) < 1e-9);
  require(std::fabs(nine.netSum - 500.0 / 24.0) < 1e-9);
  require(std::fabs(thirteen.netSum - 500) < 1e-9);

  // Each peak has a separate local baseline, including in a 600-point scan.
  for (std::size_t i = 240; i <= 390; ++i)
    samples[i] = 1000;
  for (int d = -4; d <= 4; ++d)
    samples[310 + d] += uint16_t((5 - std::abs(d)) * 15);
  const auto secondNine = calculate(samples.data(), samples.size(), 240,
                                    390, 60, Method::LinearFit);
  const auto secondThirteen = calculate(samples.data(), samples.size(), 240,
                                        390, 60, Method::SideMean);
  require(secondNine.ok() && secondThirteen.ok());
  require(secondNine.peakIndex == 310);
  require(std::fabs(secondNine.intercept - 1000) < 1e-9);
  require(std::fabs(secondNine.netSum - 375.0 / 24.0) < 1e-9);
  require(std::fabs(secondThirteen.netSum - 375) < 1e-9);

  // A constant plateau does not qualify as a 13-mode local maximum because
  // the first global maximum lies at the search interval boundary.
  std::vector<uint16_t> plateau(100, 200);
  const auto none = calculate(plateau.data(), plateau.size(), 20, 80,
                              30, Method::SideMean);
  require(none.status == Status::NoValidPeak);
  require(none.netSum == 0);

  // Exact mode-13 width is impossible in the given search region.
  std::vector<uint16_t> narrow(100, 100);
  narrow[50] = 500;
  const auto invalid = calculate(narrow.data(), narrow.size(), 45, 55,
                                 30, Method::SideMean);
  require(invalid.status == Status::InsufficientPoints);

  // The mode-13 area uses signed subtraction without an intermediate clamp.
  std::vector<uint16_t> negative(100, 199);
  for (std::size_t i = 21; i <= 80; ++i)
    negative[i] = 0;
  negative[50] = 200;
  const auto signedArea = calculate(negative.data(), negative.size(),
                                     10, 90, 60, Method::SideMean);
  require(signedArea.ok());
  require(std::fabs(signedArea.netSum -
                    (signedArea.rawSum - 60.0 * signedArea.intercept)) < 1e-9);
  return 0;
}
