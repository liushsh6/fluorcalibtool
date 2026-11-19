#pragma once

// Instruction-derived portable CalcPeak implementation. The supplied vendor DLL
// uses x87 arithmetic and binary32 stores. Invalid memory accesses are rejected.
#include "VendorFloat.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace fluor_peak {
enum Status {
  Ok,
  InvalidInput,
  UnsupportedAlgorithm,
  InsufficientPoints,
  NoPeak
};
struct PeakConfig {
  uint8_t type;
  uint16_t start, end;
  uint8_t number, algorithm;
  PeakConfig(uint8_t t = 0, uint16_t s = 0, uint16_t e = 0, uint8_t n = 1,
             uint8_t a = 0)
      : type(t), start(s), end(e), number(n), algorithm(a) {}
};
struct Options {
  uint8_t reference_peak, background_mode;
  Options(uint8_t r = 0, uint8_t b = 0)
      : reference_peak(r), background_mode(b) {}
};
struct PeakResult {
  uint8_t type;
  Status status;
  int peak_index, left, right;
  float value;
  uint32_t raw_bits;
  float baseline_slope, baseline_intercept, divisor;
  bool has_baseline;
  std::vector<double> samples;
  std::vector<std::size_t> sample_indices;
  float vendor_slope, vendor_intercept;
  uint32_t vendor_valley;
  PeakResult()
      : type(0), status(Ok), peak_index(0), left(0), right(0), value(0),
        raw_bits(0), baseline_slope(0), baseline_intercept(0), divisor(1),
        has_baseline(false), vendor_slope(0), vendor_intercept(0),
        vendor_valley(0) {}
};
struct ScanResult {
  Status status;
  uint32_t baseline;
  std::vector<PeakResult> peaks;
  ScanResult() : status(Ok), baseline(0) {}
};
namespace detail {
inline uint32_t bits(float x) {
  uint32_t b;
  std::memcpy(&b, &x, 4);
  return b;
}
struct AccessError {};
struct Scan {
  const uint32_t *raw;
  int n;
  uint32_t at(int i) const {
    if (i < 0 || i >= n)
      throw AccessError();
    return raw[i];
  }
};
inline void sample(PeakResult &out, int index, float value) {
  out.sample_indices.push_back(static_cast<std::size_t>(index));
  out.samples.push_back(value);
}
inline void fixedWindow(int peak, int width, int n, int &left, int &right) {
  left = peak - width / 2;
  right = left + width - 1;
  if (right > n - 2) {
    right = n - 1;
    left = right - width + 1;
  }
  left = std::max(0, left);
}
inline float rawSum(const Scan &scan, PeakResult &out, int left, int right) {
  float sum = 0;
  for (int i = left; i <= right; ++i) {
    const float x = f32(scan.at(i));
    sample(out, i, x);
    sum = f32(VendorFloat(sum) + x);
  }
  return sum;
}
// Helper 0x668d73c1: highest immediate-neighbor local maximum, followed by
// the midpoint of its equal-valued plateau. The search excludes both ends.
inline int reference(const Scan &scan, int start, int end) {
  int selected = -1;
  uint32_t maximum = 0;
  for (int i = start + 1; i < end - 1; ++i) {
    const uint32_t x = scan.at(i);
    if (x >= scan.at(i - 1) && x >= scan.at(i + 1)) {
      if (selected < 0)
        selected = i;
      if (x > maximum) {
        selected = i;
        maximum = x;
      }
    }
  }
  if (selected < 0)
    selected = (start + end) / 2;
  selected = std::min(selected, scan.n - 1);
  int i = selected;
  while (scan.at(i) == scan.at(selected))
    ++i;
  return (selected + i - 1) / 2;
}
inline int localMaximum(const Scan &scan, int left, int right) {
  int peak = -1;
  uint32_t maximum = 0;
  for (int i = left; i <= right && i < scan.n; ++i) {
    const uint32_t x = scan.at(i);
    if (x >= scan.at(i - 2) && x >= scan.at(i - 1) && x >= scan.at(i + 1) &&
        x >= scan.at(i + 2) && x > maximum) {
      peak = i;
      maximum = x;
    }
  }
  return peak;
}
inline int derivativeEdge(const std::vector<float> &d, int peak, int direction,
                          int limit) {
  int i = peak + (3 * (limit - peak)) / 10;
  if (direction < 0) {
    while (i > limit) {
      if (i < 0 || i >= static_cast<int>(d.size()))
        throw AccessError();
      if (!(d[i] > 0))
        break;
      --i;
    }
    return i + 1;
  }
  while (i < limit) {
    if (i < 0 || i >= static_cast<int>(d.size()))
      throw AccessError();
    if (!(d[i] < 0))
      break;
    ++i;
  }
  return i - 1;
}
struct Line {
  double intercept, slope;
};
inline Line fit(const Scan &scan, const std::vector<int> &indices) {
  double sx = 0, sy = 0, sxy = 0, sxx = 0;
  for (size_t k = 0; k < indices.size(); ++k) {
    const double x = indices[k], y = scan.at(indices[k]);
    sx = f64(VendorFloat(sx) + x);
    sy = f64(VendorFloat(sy) + y);
    sxy = f64(VendorFloat(x) * y + sxy);
    sxx = f64(VendorFloat(x) * x + sxx);
  }
  double divisor =
      f64(VendorFloat(indices.size()) * sxx - VendorFloat(sx) * sx);
  if (std::fabs(divisor) < 1e-8)
    divisor = 1;
  Line line;
  line.intercept =
      f64((VendorFloat(sxx) * sy - VendorFloat(sx) * sxy) / divisor);
  line.slope =
      f64((VendorFloat(indices.size()) * sxy - VendorFloat(sx) * sy) / divisor);
  return line;
}
inline void setLine(PeakResult &out, const Line &line) {
  out.has_baseline = true;
  out.baseline_slope = f32(line.slope);
  out.baseline_intercept = f32(line.intercept);
  out.vendor_slope = out.baseline_slope;
  out.vendor_intercept = out.baseline_intercept;
}
inline float residual(const Scan &scan, int i, const Line &line) {
  const float baseline = f32(VendorFloat(line.slope) * i + line.intercept);
  return f32(VendorFloat(f32(scan.at(i))) - baseline);
}
inline float positiveArea(const Scan &scan, PeakResult &out, int left,
                          int right, const Line &line, int &first, int &last) {
  float sum = 0;
  for (int i = left; i <= right; ++i) {
    const float x = residual(scan, i, line);
    sample(out, i, x);
    if (x > 0) {
      if (std::fabs(sum) < 1e-8)
        first = i;
      sum = f32(VendorFloat(sum) + x);
      last = i;
    }
  }
  return sum;
}
// 0x668d76bc: grow M central points, fit the remaining centered W-point
// support, sum positive residuals, and report the first/last positive point.
inline float adaptiveBaseline(const Scan &scan, PeakResult &out, int peak,
                              int width, int central) {
  int left = peak, right = peak;
  while (right - left + 1 < central) {
    if (scan.at(left - 1) >= scan.at(right + 1)) {
      if (left - 1 > 0)
        --left;
      else
        ++right;
    } else {
      if (right + 1 < scan.n - 1)
        ++right;
      else
        --left;
    }
  }
  const int selectedLeft = left, selectedRight = right;
  left = std::max(0, peak - width / 2);
  right = std::min(scan.n - 1, peak - width / 2 + width - 1);
  std::vector<int> support;
  for (int i = left; i < selectedLeft; ++i)
    support.push_back(i);
  for (int i = selectedRight + 1; i <= right; ++i)
    support.push_back(i);
  const Line line = fit(scan, support);
  setLine(out, line);
  int first = left, last = right;
  const float sum =
      positiveArea(scan, out, selectedLeft, selectedRight, line, first, last);
  out.left = first;
  out.right = last;
  return sum;
}
// 0x668d79d2 uses symmetric side supports and an inclusive central interval.
inline float symmetricBaseline(const Scan &scan, PeakResult &out, int peak,
                               int width, int central) {
  int left = peak - width / 2, right = left + width - 1;
  if (left < 0) {
    left = 0;
    right = width - 1;
  } else if (right > scan.n - 1) {
    right = scan.n - 1;
    left = right - width + 1;
  }
  const int h = (width - central) / 2;
  std::vector<int> support;
  for (int j = 0; j < h; ++j)
    support.push_back(left + j);
  for (int j = h - 1; j >= 0; --j)
    support.push_back(right - j);
  const Line line = fit(scan, support);
  setLine(out, line);
  int first = 0, last = 0;
  return positiveArea(scan, out, peak - central / 2, peak + central / 2, line,
                      first, last);
}
inline void growGlobal(const Scan &scan, int width, int &left, int &right) {
  for (int remaining = width - 1; remaining > 0; --remaining) {
    if (left == 0)
      ++right;
    else if (right == scan.n - 1)
      --left;
    else if (scan.at(left - 1) > scan.at(right + 1))
      --left;
    else
      ++right;
  }
}
inline void growRegion(const Scan &scan, int width, int start, int end,
                       int &left, int &right, bool strict) {
  for (int remaining = width - 1; remaining > 0; --remaining) {
    if (!strict && left == start) {
      ++right;
      continue;
    }
    if (!strict && right == end) {
      --left;
      continue;
    }
    if (scan.at(left - 1) > scan.at(right + 1)) {
      if (!strict || left - 1 > start)
        --left;
      else
        ++right;
    } else {
      if (!strict || right + 1 < end)
        ++right;
      else
        --left;
    }
  }
}
inline void calculate(const Scan &scan, const PeakConfig &cfg,
                      const std::vector<float> &d, int &reportedLeft,
                      PeakResult &out) {
  const int width = cfg.number, method = cfg.algorithm,
            central = std::max(
                1, static_cast<int>(width * static_cast<double>(0.4f)));
  int left = cfg.start, right = cfg.end, peak = (left + right) / 2;
  out.peak_index = peak;
  if (method <= 1) {
    fixedWindow(peak, width, scan.n, left, right);
    out.value = rawSum(scan, out, left, right);
    out.divisor = method == 0 ? width : 1;
  } else if (method == 2 || method == 3) {
    if (method == 2) {
      const int center = peak - 1;
      reportedLeft = std::max(0, center - 20);
      int searchRight = std::min(scan.n - 1, center + 20);
      peak = localMaximum(scan, reportedLeft, searchRight);
      if (peak < 0)
        peak = center;
      const int shift = peak - (left + right) / 2;
      left += shift;
      right += shift;
    }
    left = std::max(4, left);
    right = std::min(scan.n - 7, right);
    left = derivativeEdge(d, peak, -1, left);
    right = derivativeEdge(d, peak, 1, right);
    const float yl = f32(scan.at(left)), yr = f32(scan.at(right));
    const float slope = f32((VendorFloat(yr) - yl) / (right - left + 1));
    const float intercept =
        f32(VendorFloat(f32(scan.at(right))) - VendorFloat(right) * slope);
    Line line = {intercept, slope};
    setLine(out, line);
    if (method == 3)
      fixedWindow(peak, width, scan.n, left, right);
    int first = reportedLeft, last = left;
    out.value = positiveArea(scan, out, left, right, line, first, last);
    reportedLeft = first;
    out.divisor = method == 2 ? right - left + 1 : width;
    out.left = first;
    out.right = last;
  } else if (method >= 4 && method <= 6) {
    right = std::min(scan.n, right);
    if (right - left + 1 > 400)
      throw AccessError(); // Original fixed sorting workspace.
    uint32_t maximum = scan.at(left);
    peak = left;
    for (int i = left + 1; i <= right; ++i)
      if (scan.at(i) > maximum) {
        maximum = scan.at(i);
        peak = i;
      }
    left = right = peak;
    if (method <= 5) {
      growRegion(scan, width, cfg.start, cfg.end, left, right, true);
      out.value = rawSum(scan, out, left, right);
      out.divisor = method == 4 ? width : 1;
    } else {
      out.value = adaptiveBaseline(scan, out, peak, width, central);
      out.divisor = central;
    }
  } else if (method == 7 || method == 8 || method == 9 || method == 11) {
    peak = localMaximum(scan, left, right);
    if (method == 9) {
      if (peak < 0) {
        peak = (left + right) / 2 - 1;
        out.left = left;
        out.right = right;
        out.value = 0;
      } else
        out.value = adaptiveBaseline(scan, out, peak, width, central);
      out.divisor = central;
    } else {
      if (peak < 0)
        peak = (left + right) / 2 - 1;
      left = right = peak;
      growGlobal(scan, width, left, right);
      if (method == 11) {
        float sum = f32(scan.at(peak));
        sample(out, peak, sum);
        for (int j = 1; j <= width; ++j) {
          float x = f32(scan.at(peak + j));
          sample(out, peak + j, x);
          sum = f32(VendorFloat(sum) + x);
          const int idx = peak - j >= 0 ? peak - j : peak;
          x = f32(scan.at(idx));
          sample(out, idx, x);
          sum = f32(VendorFloat(sum) + x);
        }
        out.value = sum;
        out.divisor = 2 * width + 1;
      } else {
        out.value = rawSum(scan, out, left, right);
        out.divisor = method == 7 ? width : 1;
      }
    }
  } else if (method == 10 || method == 12) {
    const int center = peak - 1;
    left = std::max(0, center - 25);
    right = std::min(scan.n - 1, center + 25);
    peak = left;
    for (int i = left; i <= right; ++i)
      if (scan.at(i) > scan.at(peak))
        peak = i;
    if (method == 12 && (peak == left || peak == right ||
                         f32(scan.at(peak)) < f32(scan.at(peak - 1)) ||
                         f32(scan.at(peak)) < f32(scan.at(peak + 1)))) {
      out.value = 0;
      peak = (left + right) / 2 - 1;
    } else
      out.value = symmetricBaseline(scan, out, peak, width, central);
    out.divisor = central;
    left = peak - central / 2;
    right = peak + central / 2 - 1;
  } else { // Method 13, side-mean subtraction.
    uint32_t maximum = 0;
    int candidate = 0;
    peak = -1;
    for (int i = left; i < right && i < scan.n; ++i)
      if (scan.at(i) > maximum) {
        maximum = scan.at(i);
        candidate = i;
      }
    bool valid = candidate >= left + 3 && candidate <= right - 3;
    if (valid)
      for (int j = 1; j <= 3; ++j)
        if (scan.at(candidate) < scan.at(candidate - j) ||
            scan.at(candidate) < scan.at(candidate + j))
          valid = false;
    if (valid)
      peak = candidate;
    out.value = 0;
    if (peak > 0) {
      int areaLeft = peak, areaRight = peak;
      growRegion(scan, width, left, right, areaLeft, areaRight, false);
      float sum = 0;
      int actualCount = 0;
      for (int i = areaLeft; i <= areaRight && i < scan.n; ++i) {
        const float x = f32(scan.at(i));
        sample(out, i, x);
        sum = f32(VendorFloat(sum) + x);
        ++actualCount;
      }
      int outerLeft = areaLeft, outerRight = areaRight;
      float background = 0;
      for (int j = 0; j < 5; ++j) {
        int index;
        if (outerLeft <= left)
          index = ++outerRight;
        else
          index = --outerLeft;
        background = f32(VendorFloat(background) + f32(scan.at(index)));
        if (outerRight >= right)
          index = --outerLeft;
        else
          index = ++outerRight;
        background = f32(VendorFloat(background) + f32(scan.at(index)));
      }
      background = f32(VendorFloat(background) / 10);
      out.has_baseline = true;
      out.baseline_intercept = background;
      out.value = f32(VendorFloat(sum) - VendorFloat(actualCount) * background);
      for (size_t j = 0; j < out.samples.size(); ++j)
        out.samples[j] = f32(VendorFloat(out.samples[j]) - background);
      left = areaLeft;
      right = areaRight;
    }
  }
  out.peak_index = peak;
  if (method != 2 && method != 3 && method != 6 && method != 9) {
    out.left = left;
    out.right = right;
  }
  // The DLL stores both bounds in uint16 fields, including fallback bounds.
  out.left = uint16_t(out.left);
  out.right = uint16_t(out.right);
  out.value = f32(VendorFloat(out.value) / out.divisor);
}
} // namespace detail

inline ScanResult analyze(const uint32_t *samples, size_t count,
                          const PeakConfig *peaks, size_t peakCount,
                          Options options = Options()) {
  ScanResult result;
  if (!samples || !peaks || !count || count > 2560 || !peakCount ||
      peakCount > 6 || options.background_mode > 2) {
    result.status = InvalidInput;
    return result;
  }
  for (size_t k = 0; k < peakCount; ++k) {
    if (!peaks[k].number || peaks[k].start > peaks[k].end ||
        peaks[k].end > count) {
      result.status = InvalidInput;
      return result;
    }
    if (peaks[k].algorithm > 13) {
      result.status = UnsupportedAlgorithm;
      return result;
    }
  }
  detail::Scan scan = {samples, static_cast<int>(count)};
  const uint32_t minimum = *std::min_element(samples, samples + count);
  try {
    std::vector<PeakConfig> config(peaks, peaks + peakCount);
    std::vector<float> derivative(count, 0);
    for (int i = 2; i < scan.n - 3; ++i)
      derivative[i] =
          detail::f32((detail::VendorFloat(detail::f32(scan.at(i + 3))) -
                       detail::f32(scan.at(i - 2))) /
                      5);
    int reference;
    if (options.reference_peak && options.reference_peak <= peakCount) {
      const PeakConfig &r = config[options.reference_peak - 1];
      reference = detail::reference(scan, r.start, r.end);
    } else
      reference = detail::reference(scan, 0, scan.n);
    int shift = 0;
    for (size_t k = 0; k < peakCount; ++k)
      if (config[k].start <= reference && config[k].end >= reference) {
        shift = reference - (config[k].start + config[k].end) / 2;
        break;
      }
    if (config[0].algorithm <= 3 || config[0].algorithm == 10 ||
        config[0].algorithm == 12)
      for (size_t k = 0; k < peakCount; ++k) {
        config[k].start = static_cast<uint16_t>(
            std::max(0, static_cast<int>(config[k].start) + shift));
        config[k].end = static_cast<uint16_t>(
            std::min(scan.n - 1, static_cast<int>(config[k].end) + shift));
      }
    int reportedLeft = 0;
    for (size_t k = 0; k < peakCount; ++k) {
      PeakResult out;
      out.type = config[k].type;
      detail::calculate(scan, config[k], derivative, reportedLeft, out);
      result.peaks.push_back(out);
    }
    bool subtract = options.background_mode == 1;
    const float threshold =
        detail::f32(detail::VendorFloat(minimum) * 1.05 + 5.0);
    if (options.background_mode == 2)
      for (size_t k = 0; k < peakCount; ++k)
        if (result.peaks[k].value < threshold)
          subtract = true;
    if (subtract && config[0].algorithm <= 1)
      for (size_t k = 0; k < peakCount; ++k) {
        const uint32_t amount =
            minimum * (config[0].algorithm == 1 ? config[k].number : 1);
        result.peaks[k].value = detail::f32(
            detail::VendorFloat(result.peaks[k].value) - detail::f32(amount));
        result.peaks[k].has_baseline = true;
        result.peaks[k].baseline_intercept = detail::f32(
            detail::VendorFloat(result.peaks[k].baseline_intercept) +
            detail::f32(minimum));
        for (size_t j = 0; j < result.peaks[k].samples.size(); ++j)
          result.peaks[k].samples[j] =
              detail::f32(detail::VendorFloat(result.peaks[k].samples[j]) -
                          detail::f32(minimum));
      }
    for (size_t k = 0; k + 1 < peakCount; ++k) {
      float valley = detail::f32(scan.at(result.peaks[k].peak_index));
      for (int i = result.peaks[k].peak_index + 1;
           i < result.peaks[k + 1].peak_index; ++i)
        valley = std::min(valley, detail::f32(scan.at(i)));
      result.peaks[k].vendor_valley =
          static_cast<uint32_t>(static_cast<uint64_t>(valley));
    }
    result.baseline = result.peaks[0].vendor_valley;
    for (size_t k = 0; k + 1 < peakCount; ++k)
      result.baseline =
          std::min(result.baseline, result.peaks[k].vendor_valley);
    for (size_t k = 0; k < peakCount; ++k)
      result.peaks[k].raw_bits = detail::bits(result.peaks[k].value);
  } catch (const detail::AccessError &) {
    result.status = InsufficientPoints;
    while (result.peaks.size() < peakCount) {
      PeakResult p;
      p.type = peaks[result.peaks.size()].type;
      result.peaks.push_back(p);
    }
    for (size_t k = 0; k < peakCount; ++k)
      result.peaks[k].status = InsufficientPoints;
  }
  return result;
}
} // namespace fluor_peak
