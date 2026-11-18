#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// Reconstructed from LABExTool V2.0.16.1 CalcPeak / CalcLBArea disassembly.
// Vendor-specific edge behaviour is not guaranteed byte-for-byte equivalent.
namespace labex_baseline {

enum class Method { LinearFit, SideMean };
enum class Status {
  Ok,
  InvalidRange,
  InsufficientPoints,
  NoValidPeak,
  FittingFailed
};

struct Result {
  Status status = Status::InvalidRange;
  std::size_t peakIndex = 0;
  std::size_t left = 0, right = 0;
  double slope = 0, intercept = 0;
  double rawSum = 0, netSum = 0, divisor = 1;
  std::vector<double> netSamples;
  bool ok() const { return status == Status::Ok; }
  double baselineAt(std::size_t index) const {
    return slope * double(index) + intercept;
  }
};

// Bounds are inclusive. The algorithm-9 line fit may use points outside the
// configured peak SEARCH interval, as seen in the original CalcLBArea helper.
inline Result calculate(const uint16_t *data, std::size_t sampleCount,
                        std::size_t searchLeft, std::size_t searchRight,
                        std::size_t width, Method method) {
  Result result;
  if (!data || sampleCount < 7 || searchLeft > searchRight ||
      searchRight >= sampleCount || width == 0 || width > sampleCount)
    return result;

  if (method == Method::LinearFit) {
    // Mode 9: highest peak satisfying the 2-neighbor maximum test.
    bool found = false;
    uint16_t maximum = 0;
    for (std::size_t i = std::max<std::size_t>(searchLeft, 2);
         i <= searchRight && i + 2 < sampleCount; ++i) {
      const uint16_t y = data[i];
      if (y >= data[i-2] && y >= data[i-1] &&
          y >= data[i+1] && y >= data[i+2] &&
          (!found || y > maximum)) {
        maximum = y;
        result.peakIndex = i;
        found = true;
      }
    }
    if (!found) {
      result.status = Status::NoValidPeak;
      return result;
    }

    // Mode 9 uses trunc(width * 0.4f) as both grown peak-region length and
    // normalization divisor; this differs from an unnormalized area sum.
    const std::size_t target = std::max<std::size_t>(
        1, static_cast<std::size_t>(float(width) * 0.4f));
    std::size_t left = result.peakIndex, right = result.peakIndex;
    while (right - left + 1 < target) {
      const bool canLeft = left > 1;
      const bool canRight = right + 2 < sampleCount;
      if (!canLeft && !canRight) {
        result.status = Status::InsufficientPoints;
        return result;
      }
      if (!canLeft) ++right;
      else if (!canRight) --left;
      else if (data[left-1] >= data[right+1]) --left;
      else ++right;
    }

    // Linear least-squares background uses the points in a width-sized
    // window around the peak EXCLUDING the grown peak region.
    const std::int64_t idealLeft = std::int64_t(result.peakIndex) -
                                   std::int64_t(width / 2);
    const std::int64_t idealRight = idealLeft + std::int64_t(width) - 1;
    const std::size_t fitLeft = std::size_t(std::max<std::int64_t>(0, idealLeft));
    const std::size_t fitRight = std::size_t(std::min<std::int64_t>(
        std::int64_t(sampleCount - 1), idealRight));
    double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
    const double origin = double(result.peakIndex);
    for (std::size_t i = fitLeft; i <= fitRight; ++i) {
      if (i >= left && i <= right) continue;
      const double x = double(i) - origin;
      const double y = double(data[i]);
      n += 1;
      sx += x; sy += y; sxx += x*x; sxy += x*y;
    }
    const double denominator = n*sxx - sx*sx;
    if (n < 2 || std::fabs(denominator) <= 1e-12) {
      result.status = Status::FittingFailed;
      return result;
    }
    result.slope = (n*sxy - sx*sy) / denominator;
    result.intercept = (sy - result.slope*sx) / n - result.slope*origin;
    result.left = left; result.right = right;
    result.divisor = double(target);
    result.netSamples.reserve(right - left + 1);
    for (std::size_t i = left; i <= right; ++i) {
      const double raw = double(data[i]);
      const double net = std::max(0.0, raw - result.baselineAt(i));
      result.rawSum += raw;
      result.netSum += net;
      result.netSamples.push_back(net);
    }
    result.netSum /= result.divisor;
    result.status = Status::Ok;
    return result;
  }

  // Mode 13: highest raw value in the search interval, requiring that
  // the peak is not below any of its three neighbors on either side.
  std::size_t peak = searchLeft;
  for (std::size_t i = searchLeft; i <= searchRight; ++i)
    if (data[i] > data[peak]) peak = i;
  result.peakIndex = peak;
  if (peak < searchLeft + 3 || peak + 3 > searchRight) {
    result.status = Status::NoValidPeak;
    return result;
  }
  for (int d = 1; d <= 3; ++d)
    if (data[peak] < data[peak-d] || data[peak] < data[peak+d]) {
      result.status = Status::NoValidPeak;
      return result;
    }
  if (width > searchRight - searchLeft + 1) {
    result.status = Status::InsufficientPoints;
    return result;
  }

  // Mode 13 grows N points toward the higher immediate neighbor.
  std::size_t left = peak, right = peak;
  while (right-left+1 < width) {
    if (left == searchLeft) ++right;
    else if (right == searchRight) --left;
    else if (data[left-1] > data[right+1]) --left;
    else ++right;
  }
  result.left = left; result.right = right;
  double sum = 0;
  for (std::size_t i = left; i <= right; ++i)
    sum += double(data[i]);
  result.rawSum = sum;

  // Mode 13 samples 10 more points outside the selected area, normally
  // five on each side. At a boundary it borrows from the available side.
  std::size_t bLeft = left, bRight = right;
  double backgroundTotal = 0;
  for (int j = 0; j < 5; ++j) {
    if (bLeft > searchLeft) backgroundTotal += data[--bLeft];
    else if (bRight < searchRight) backgroundTotal += data[++bRight];
    else { result.status = Status::InsufficientPoints; return result; }

    if (bRight < searchRight) backgroundTotal += data[++bRight];
    else if (bLeft > searchLeft) backgroundTotal += data[--bLeft];
    else { result.status = Status::InsufficientPoints; return result; }
  }
  result.intercept = backgroundTotal / 10.0;
  result.netSum = sum - double(width) * result.intercept;
  result.netSamples.reserve(width);
  for (std::size_t i = left; i <= right; ++i)
    result.netSamples.push_back(double(data[i]) - result.intercept);
  result.status = Status::Ok;
  return result;
}
} // namespace labex_baseline
