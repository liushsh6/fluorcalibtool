#include "database/calibfit/fluor/PeakAlgorithms.hpp"
#ifdef NDEBUG
#undef NDEBUG // Verification remains active in Release builds.
#endif
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
  using namespace fluor_peak;
  std::vector<uint32_t> raw(80);
  for (size_t i = 0; i < raw.size(); ++i)
    raw[i] = 100 + static_cast<uint32_t>(i);
  PeakConfig peak;
  peak.type = 7;
  peak.start = 20;
  peak.end = 40;
  peak.number = 10;
  peak.algorithm = 0;
  Options reference;
  reference.reference_peak = 1;
  ScanResult average = analyze(raw.data(), raw.size(), &peak, 1, reference);
  assert(average.status == Ok && average.peaks.size() == 1);
  assert(average.peaks[0].type == 7);
  assert(average.peaks[0].peak_index == 30);
  assert(average.peaks[0].left == 25 && average.peaks[0].right == 34);
  assert(average.peaks[0].value == 129.5f);
  assert(average.baseline ==
         0); // Vendor finalization sets the last interpeak valley to zero.
  peak.algorithm = 1;
  assert(analyze(raw.data(), raw.size(), &peak, 1, reference).peaks[0].value ==
         1295.f);
  Options background = reference;
  background.background_mode = 1;
  assert(analyze(raw.data(), raw.size(), &peak, 1, background).peaks[0].value ==
         295.f);
  assert(analyze(NULL, 80, &peak, 1).status == InvalidInput);
  peak.algorithm = 14;
  assert(analyze(raw.data(), raw.size(), &peak, 1).status ==
         UnsupportedAlgorithm);
  peak.algorithm = 0;
  peak.number = 0;
  assert(analyze(raw.data(), raw.size(), &peak, 1).status == InvalidInput);

  // Original CalcPeak x86 machine-code vectors, Gaussian ADC scan, option bytes 0/0.
  std::vector<uint32_t> gaussian(600, 100);
  const uint32_t pulse[] = {
      100,  100,  100,  100, 100, 100, 100, 100,  100,  101,  101,  101,  102,
      102,  103,  104,  106, 108, 111, 114, 118,  124,  131,  139,  150,  162,
      177,  195,  216,  241, 269, 301, 337, 377,  421,  468,  518,  572,  627,
      684,  741,  798,  852, 904, 952, 995, 1031, 1061, 1082, 1096, 1100, 1096,
      1082, 1061, 1031, 995, 952, 904, 852, 798,  741,  684,  627,  572,  518,
      468,  421,  377,  337, 301, 269, 241, 216,  195,  177,  162,  150,  139,
      131,  124,  118,  114, 111, 108, 106, 104,  103,  102,  102,  101,  101,
      101,  100,  100,  100, 100, 100, 100, 100,  100,  100};
  for (size_t i = 0; i < sizeof(pulse) / sizeof(*pulse); ++i)
    gaussian[50 + i] = pulse[i];
  const uint32_t expectedBits[] = {
      0x44074000, 0x46fd9800, 0x43970ba3, 0x43dc8000, 0x44074000,
      0x46fd9800, 0x441e9800, 0x44074000, 0x46fd9800, 0x441e9800,
      0x44220fe3, 0x439fd9eb, 0x44220fe3, 0x46ca0800};
  const int expectedLeft[] = {70, 70, 59, 70, 71, 71, 88,
                              71, 71, 88, 88, 71, 88, 71};
  const int expectedRight[] = {129, 129, 141, 129, 130, 130, 111,
                               130, 130, 111, 111, 130, 111, 130};
  peak.start = 40;
  peak.end = 145;
  peak.number = 60;
  for (uint8_t method = 0; method < 14; ++method) {
    peak.algorithm = method;
    const ScanResult got = analyze(gaussian.data(), gaussian.size(), &peak, 1);
    assert(got.status == Ok && got.peaks.size() == 1);
    assert(got.peaks[0].peak_index == 100);
    assert(got.peaks[0].left == expectedLeft[method] &&
           got.peaks[0].right == expectedRight[method]);
    if (got.peaks[0].raw_bits != expectedBits[method]) {
      std::cerr << "method " << int(method) << " bits " << std::hex
                << got.peaks[0].raw_bits << " expected " << expectedBits[method]
                << std::dec << "\n";
      return 1;
    }
  }

  // Summation support differs from the vendor-reported bounds in mode 10.
  peak.algorithm = 10;
  PeakResult ten = analyze(gaussian.data(), gaussian.size(), &peak, 1).peaks[0];
  assert(ten.divisor == 24 && ten.samples.size() == 25);
  assert(ten.sample_indices.front() == 88 && ten.sample_indices.back() == 112);
  assert(ten.left == 88 && ten.right == 111 && ten.has_baseline);
  assert(ten.vendor_slope == ten.baseline_slope &&
         ten.vendor_intercept == ten.baseline_intercept);
  peak.algorithm = 11;
  PeakResult eleven =
      analyze(gaussian.data(), gaussian.size(), &peak, 1).peaks[0];
  assert(eleven.samples.size() == 121 && eleven.sample_indices.size() == 121);
  assert(eleven.sample_indices[0] == 100 && eleven.sample_indices[1] == 101 &&
         eleven.sample_indices[2] == 99);
  peak.algorithm = 13;
  PeakResult thirteen =
      analyze(gaussian.data(), gaussian.size(), &peak, 1).peaks[0];
  assert(thirteen.has_baseline && thirteen.baseline_intercept == 110);
  assert(thirteen.vendor_intercept == 0 && thirteen.vendor_slope == 0);

  // DLL-defined zero results retain their original diagnostic geometry.
  std::vector<uint32_t> ramp(600);
  for (size_t i = 0; i < ramp.size(); ++i)
    ramp[i] = 100 + static_cast<uint32_t>(i);
  const uint8_t zeroMethods[] = {2, 9, 12, 13};
  const int zeroPeaks[] = {91, 91, 90, -1}, zeroLeft[] = {71, 40, 78, 40},
            zeroRight[] = {40, 145, 101, 145};
  for (size_t k = 0; k < 4; ++k) {
    peak.algorithm = zeroMethods[k];
    const ScanResult got = analyze(ramp.data(), ramp.size(), &peak, 1);
    assert(got.status == Ok && got.peaks[0].raw_bits == 0);
    assert(got.peaks[0].peak_index == zeroPeaks[k] &&
           got.peaks[0].left == zeroLeft[k] &&
           got.peaks[0].right == zeroRight[k]);
  }
  peak.algorithm = 3;
  assert(analyze(ramp.data(), ramp.size(), &peak, 1).peaks[0].raw_bits ==
         0x3cf84000);

  // Automatic subtraction compares the branch result with globalMin*1.05+5.
  std::vector<uint32_t> low(600, 100);
  low[100] = 101;
  peak.algorithm = 0;
  assert(analyze(low.data(), low.size(), &peak, 1, Options(0, 2))
             .peaks[0]
             .raw_bits == 0x3c889000);
  peak.algorithm = 1;
  assert(analyze(low.data(), low.size(), &peak, 1, Options(0, 2))
             .peaks[0]
             .raw_bits == 0x45bb8800);

  // Shared subtraction enriches an existing baseline instead of replacing it.
  std::vector<uint32_t> mixed = gaussian;
  for (size_t i = 0; i < sizeof(pulse) / sizeof(*pulse); ++i)
    mixed[310 + i] = pulse[i];
  PeakConfig pair[] = {PeakConfig(0, 40, 145, 60, 0),
                       PeakConfig(1, 300, 405, 60, 9)};
  const PeakResult mixedRaw =
      analyze(mixed.data(), mixed.size(), pair, 2).peaks[1];
  const PeakResult mixedCorrected =
      analyze(mixed.data(), mixed.size(), pair, 2, Options(0, 1)).peaks[1];
  assert(
      mixedCorrected.baseline_intercept ==
      detail::f32(static_cast<long double>(mixedRaw.baseline_intercept) + 100));
  assert(mixedCorrected.vendor_intercept == mixedRaw.vendor_intercept);

  // The DLL's unbounded plateau walk and edge neighbor reads are errors here.
  std::vector<uint32_t> flat(600, 100);
  for (uint8_t method = 0; method < 14; ++method) {
    peak.algorithm = method;
    assert(analyze(flat.data(), flat.size(), &peak, 1).status ==
           InsufficientPoints);
  }
  peak = PeakConfig(0, 0, 100, 60, 7);
  assert(analyze(gaussian.data(), gaussian.size(), &peak, 1).status ==
         InsufficientPoints);

  // Original method 13 treats end==count as an exclusive maximum-search end.
  std::vector<uint32_t> exclusiveEnd(128);
  for (int i = 0; i < 128; ++i)
    exclusiveEnd[i] = 100 + std::max(0, 1000 - 25 * std::abs(i - 65));
  PeakConfig endConfig(0, 20, 128, 10, 13);
  const ScanResult end13 =
      analyze(exclusiveEnd.data(), exclusiveEnd.size(), &endConfig, 1);
  assert(end13.status == Ok && end13.peaks[0].raw_bits == 0x449c4000);
  assert(end13.peaks[0].peak_index == 65 && end13.peaks[0].left == 61 &&
         end13.peaks[0].right == 70);
  endConfig.algorithm = 0;
  const ScanResult end0 =
      analyze(exclusiveEnd.data(), exclusiveEnd.size(), &endConfig, 1);
  assert(end0.status == Ok && end0.peaks[0].raw_bits == 0x4481b000);
  assert(end0.peaks[0].left == 60 && end0.peaks[0].right == 69);
  endConfig.algorithm = 4;
  assert(
      analyze(exclusiveEnd.data(), exclusiveEnd.size(), &endConfig, 1).status ==
      InsufficientPoints);
  endConfig.algorithm = 0;
  endConfig.end = 129;
  assert(
      analyze(exclusiveEnd.data(), exclusiveEnd.size(), &endConfig, 1).status ==
      InvalidInput);
  endConfig.end = 127;
  assert(analyze(exclusiveEnd.data(), exclusiveEnd.size(), &endConfig, 1,
                 Options(0, 3))
             .status == InvalidInput);

  std::vector<uint32_t> sortWindow(600);
  for (int i = 0; i < 600; ++i)
    sortWindow[i] = 100 + std::max(0, 1000 - 25 * std::abs(i - 295));
  PeakConfig sortConfig(0, 50, 450, 20, 4);
  assert(analyze(sortWindow.data(), sortWindow.size(), &sortConfig, 1).status ==
         InsufficientPoints);
  sortConfig.end = 449;
  assert(analyze(sortWindow.data(), sortWindow.size(), &sortConfig, 1).status ==
         Ok);
  std::vector<uint32_t> declining(600);
  for (int i = 0; i < 600; ++i)
    declining[i] = 1000 - i;
  const PeakConfig referenceFallback(0, 0, 20, 255, 12);
  const auto fallback =
      analyze(declining.data(), declining.size(), &referenceFallback, 1);
  assert(fallback.status == Ok && fallback.peaks[0].raw_bits == 0);
  assert(fallback.peaks[0].peak_index == 16 &&
         fallback.peaks[0].left == 65501 && fallback.peaks[0].right == 66 &&
         fallback.peaks[0].samples.empty());
  std::cout << "PeakAlgorithmsTest passed\n";
}
