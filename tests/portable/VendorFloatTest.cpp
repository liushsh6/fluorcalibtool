// Exercise the fallback even on builders with a native x87 long double.
#ifndef FLUOR_PEAK_FORCE_SOFT_FLOAT
#define FLUOR_PEAK_FORCE_SOFT_FLOAT
#endif
#include "database/calibfit/fluor/PeakAlgorithms.hpp"
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {
bool roundingBoundaries() {
  using namespace fluor_peak::detail;
  const VendorFloat one(1);
  const double ulp = std::ldexp(1., -63);
  const double belowHalf =
      std::ldexp(1., -65); // Halfway to the predecessor of 1.
  if (f64((one + ulp / 2) - one) != 0 ||
      f64(((one + ulp) + ulp / 2) - one) != 2 * ulp)
    return false;
  if (f64(one - (one - belowHalf)) != 0 ||
      f64(one - (one - std::nextafter(belowHalf, 1.))) != ulp / 2)
    return false;
  const double delta = std::ldexp(1., -32);
  if (f64(one - (one + delta) * (one - delta)) != ulp / 2 ||
      f64(one / 3 - 1. / 3) != std::ldexp(683., -65))
    return false;
  // Just above a halfway case for each destination store.
  return bits(f32((one + std::ldexp(1., -24)) + ulp)) == 0x3f800001U &&
         f64((one + std::ldexp(1., -53)) + ulp) == std::nextafter(1., 2.);
}
} // namespace

int main() {
  if (!roundingBoundaries()) {
    std::cerr << "x87 rounding boundary regression\n";
    return 1;
  }
  // Original CalcPeak record d3050000c967dd4200000000c105e405e4e6733e276b6e4f.
  // A high DC offset makes the fitted-line numerator sensitive to cancellation.
  const uint16_t offsets[] = {
      80,  81,  68,  69,  97,  102, 109, 97,  90,  113, 96,  108, 98,  108,
      123, 139, 112, 147, 130, 151, 156, 134, 152, 143, 149, 166, 188, 163,
      169, 193, 174, 188, 201, 201, 187, 195, 194, 201, 225, 212, 230, 240,
      216, 254, 238, 248, 269, 261, 262, 257, 241, 229, 259, 221, 247, 217,
      232, 227, 224, 223, 215, 192, 192, 215, 181, 207, 188, 193, 188, 162,
      154, 157, 157, 145, 139, 148, 134, 157, 151, 122, 129, 142, 123, 130,
      116, 93,  122, 115, 81,  98,  107, 105, 76};
  std::vector<uint32_t> raw(1800, 4000000000U);
  for (size_t i = 0; i < sizeof(offsets) / sizeof(*offsets); ++i)
    raw[1445 + i] += offsets[i];
  const fluor_peak::PeakConfig config(0, 1453, 1533, 93, 10);
  const auto scan = fluor_peak::analyze(raw.data(), raw.size(), &config, 1);
  if (scan.status != fluor_peak::Ok || scan.peaks.size() != 1)
    return 1;
  const auto &peak = scan.peaks.front();
  if (peak.raw_bits != 0x42dd67c9U || peak.peak_index != 1491 ||
      peak.left != 1473 || peak.right != 1508 || scan.baseline != 0 ||
      peak.vendor_valley != 0 ||
      fluor_peak::detail::bits(peak.vendor_slope) != 0x3e73e6e4U ||
      fluor_peak::detail::bits(peak.vendor_intercept) != 0x4f6e6b27U) {
    std::cerr << "Method 10 precision regression, signal bits 0x" << std::hex
              << peak.raw_bits << '\n';
    return 1;
  }
}
