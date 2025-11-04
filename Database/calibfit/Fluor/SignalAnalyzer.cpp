#include "SignalAnalyzer.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

std::size_t clamp_index(std::size_t value, std::size_t minValue,
                        std::size_t maxValue) {
  if (value < minValue)
    return minValue;
  if (value > maxValue)
    return maxValue;
  return value;
}

} // namespace

int SignalAnalyzer::sm_radius = 3;
std::array<double, 7> SignalAnalyzer::sm_kernel{
    {0.03, 0.1, 0.2, 0.34, 0.2, 0.1, 0.03}};

SignalAnalyzer::SignalAnalyzer() = default;

void SignalAnalyzer::setPeakWindows(const PeakWindowArray &windows) {
  m_windows = windows;
}

void SignalAnalyzer::clearPeakWindows() {
  for (auto &win : m_windows)
    win = PeakWindow{};
}

SignalAnalyzer::SampleView
SignalAnalyzer::findPeaks(const uint16_t *samples, std::size_t count,
                          bool removeBaseline) {
  m_peakCount = 0;
  m_rawSize = 0;
  if (!samples || count == 0)
    return SampleView{m_peaks.data(), m_peakCount};

  if (count > kMaxSamples)
    count = kMaxSamples;
  for (std::size_t i = 0; i < count; ++i)
    m_rawSignal[i] = samples[i];
  m_rawSize = count;

  m_maxSignal = 0;
  for (std::size_t i = 0; i < m_rawSize; ++i)
    m_maxSignal = std::max<uint16_t>(m_maxSignal, m_rawSignal[i]);

  if (removeBaseline) {
    m_baseLine = baselineFromFlat(m_rawSignal.data(), m_rawSize);
    uint16_t correctedMax = 0;
    for (std::size_t i = 0; i < m_rawSize; ++i) {
      uint16_t &value = m_rawSignal[i];
      value = (value > m_baseLine) ? (value - m_baseLine) : 0;
      correctedMax = std::max<uint16_t>(correctedMax, value);
    }
    m_maxSignal = correctedMax;
  } else {
    m_baseLine = 0.0;
  }

  for (std::size_t i = 0; i < m_windows.size(); ++i) {
    const auto &win = m_windows[i];
    if (!win.active)
      continue;
    std::size_t start = clamp_index(win.start, 0, m_rawSize);
    std::size_t end = clamp_index(win.end, start, m_rawSize);
    if (m_peakCount < m_peaks.size())
      m_peaks[m_peakCount++] =
          static_cast<uint16_t>(findHighestPeak(start, end));
  }

  return SampleView{m_peaks.data(), m_peakCount};
}

SignalAnalyzer::SampleView
SignalAnalyzer::findPeaksBytes(const uint8_t *rawBytes, std::size_t byteCount,
                               bool removeBaseline) {
  m_peakCount = 0;
  m_rawSize = 0;
  if (!rawBytes || byteCount < 4 || (byteCount & 1))
    return SampleView{m_peaks.data(), m_peakCount};

  std::size_t sampleCount = byteCount / 2;
  if (sampleCount <= 2)
    return SampleView{m_peaks.data(), m_peakCount};
  if (sampleCount - 2 > kMaxSamples)
    sampleCount = kMaxSamples + 2;

  m_rawSize = sampleCount - 2;
  m_maxSignal = 0;
  for (std::size_t i = 0; i < m_rawSize; ++i) {
    const std::size_t byteIndex = (i + 2) * 2;
    const uint16_t value = static_cast<uint16_t>(
        (static_cast<uint16_t>(rawBytes[byteIndex]) << 8) |
        static_cast<uint16_t>(rawBytes[byteIndex + 1]));
    m_rawSignal[i] = value;
    m_maxSignal = std::max<uint16_t>(m_maxSignal, value);
  }

  if (removeBaseline) {
    m_baseLine = baselineFromFlat(m_rawSignal.data(), m_rawSize);
    uint16_t correctedMax = 0;
    for (std::size_t i = 0; i < m_rawSize; ++i) {
      uint16_t &value = m_rawSignal[i];
      value = (value > m_baseLine) ? (value - m_baseLine) : 0;
      correctedMax = std::max<uint16_t>(correctedMax, value);
    }
    m_maxSignal = correctedMax;
  } else {
    m_baseLine = 0.0;
  }

  for (std::size_t i = 0; i < m_windows.size(); ++i) {
    const auto &win = m_windows[i];
    if (!win.active)
      continue;
    std::size_t start = clamp_index(win.start, 0, m_rawSize);
    std::size_t end = clamp_index(win.end, start, m_rawSize);
    if (m_peakCount < m_peaks.size())
      m_peaks[m_peakCount++] =
          static_cast<uint16_t>(findHighestPeak(start, end));
  }

  return SampleView{m_peaks.data(), m_peakCount};
}

SignalAnalyzer::ResultView SignalAnalyzer::calcPeakResult(PeakAlgor algo) {
  auto safeVal = [&](PeakType type, std::size_t idx) -> double {
    if (idx >= m_peakCount)
      return 0.0;
    switch (algo) {
    case PeakAlgor::PCM_Peak:
      return peakMethod(type, m_peaks[idx]);
    case PeakAlgor::PCM_Area:
      return areaMethod(type, m_peaks[idx]);
    case PeakAlgor::PCM_HalfArea:
      return halfAreaMethod(type, m_peaks[idx]);
    }
    return 0.0;
  };

  m_x1 = safeVal(PeakType::PT_X1, 0);
  m_x2 = safeVal(PeakType::PT_X2, 1);
  m_x3 = safeVal(PeakType::PT_X3, 2);
  m_x4 = safeVal(PeakType::PT_X4, 3);

  m_peakValues[0] = m_x1;
  m_peakValues[1] = m_x2;
  m_peakValues[2] = m_x3;
  m_peakValues[3] = m_x4;
  return ResultView{m_peakValues.data(), m_peakValueCount};
}

double SignalAnalyzer::calcFinalResult(CalculateType calcType) {
  return SignalAnalyzer::calcResult(calcType, m_x1, m_x2, m_x3, m_x4);
}

SignalAnalyzer::ResultView SignalAnalyzer::calcFinalResultAll() {
  m_finalValues[0] = m_x1;
  m_finalValues[1] = m_x2;
  m_finalValues[2] = (m_x2 == 0.0 ? 0.0 : m_x1 / m_x2);
  m_finalValues[3] = (m_x1 == 0.0 ? 0.0 : m_x2 / m_x1);
  m_finalValues[4] = m_x3;
  m_finalValues[5] = (m_x3 == 0.0 ? 0.0 : m_x1 / m_x3);
  m_finalValues[6] = (m_x1 == 0.0 ? 0.0 : m_x3 / m_x1);
  m_finalValues[7] = (m_x3 == 0.0 ? 0.0 : m_x2 / m_x3);
  m_finalValues[8] = (m_x2 == 0.0 ? 0.0 : m_x3 / m_x2);
  m_finalValues[9] = m_x4;
  m_finalValues[10] = (m_x4 == 0.0 ? 0.0 : m_x1 / m_x4);
  m_finalValues[11] = (m_x4 == 0.0 ? 0.0 : m_x2 / m_x4);
  m_finalValues[12] = (m_x4 == 0.0 ? 0.0 : m_x3 / m_x4);
  m_finalValues[13] = (m_x1 == 0.0 ? 0.0 : m_x4 / m_x1);
  m_finalValues[14] = (m_x2 == 0.0 ? 0.0 : m_x4 / m_x2);
  m_finalValues[15] = (m_x3 == 0.0 ? 0.0 : m_x4 / m_x3);
  return ResultView{m_finalValues.data(), m_finalValueCount};
}

double SignalAnalyzer::peakMethod(PeakType peakType, std::size_t pos) const {
  const auto idx = static_cast<std::size_t>(peakType);
  if (idx >= m_windows.size())
    return 0.0;
  const auto &win = m_windows[idx];
  if (!win.active || m_rawSize == 0)
    return 0.0;

  const std::size_t left = clamp_index(
      (pos > win.width / 2) ? (pos - win.width / 2) : 0u, 0,
      m_rawSize ? m_rawSize - 1 : 0);
  const std::size_t right = clamp_index(
      std::min<std::size_t>(pos + win.width / 2, m_rawSize ? m_rawSize - 1 : 0),
      left, m_rawSize - 1);

  if (left > right)
    return 0.0;

  double sum = 0.0;
  const std::size_t count = right - left + 1;
  for (std::size_t i = left; i <= right; ++i)
    sum += m_rawSignal[i];
  return count > 0 ? (sum / static_cast<double>(count)) : 0.0;
}

double SignalAnalyzer::areaMethod(PeakType peakType, std::size_t pos) const {
  const auto idx = static_cast<std::size_t>(peakType);
  if (idx >= m_windows.size())
    return 0.0;
  const auto &win = m_windows[idx];
  if (!win.active || m_rawSize == 0)
    return 0.0;

  const std::size_t left = clamp_index(
      (pos > win.width / 2) ? (pos - win.width / 2) : 0u, 0,
      m_rawSize ? m_rawSize - 1 : 0);
  const std::size_t right = clamp_index(
      std::min<std::size_t>(pos + win.width / 2, m_rawSize ? m_rawSize - 1 : 0),
      left, m_rawSize - 1);

  if (left > right)
    return 0.0;

  double sum = 0.0;
  for (std::size_t i = left; i <= right; ++i)
    sum += m_rawSignal[i];
  return sum;
}

double SignalAnalyzer::halfAreaMethod(PeakType peakType,
                                      std::size_t pos) const {
  const auto idx = static_cast<std::size_t>(peakType);
  if (idx >= m_windows.size())
    return 0.0;
  const auto &win = m_windows[idx];
  if (!win.active || m_rawSize == 0)
    return 0.0;

  const std::size_t radius = win.width / 2;
  const std::size_t center =
      std::min<std::size_t>(pos, m_rawSize ? (m_rawSize - 1) : 0);
  return convolve(center, radius);
}

double SignalAnalyzer::calcResult(CalculateType ct, double x1, double x2,
                                  double x3, double x4) {
  switch (ct) {
  case CalculateType::CT_X1:
    return x1;
  case CalculateType::CT_X2:
    return x2;
  case CalculateType::CT_X1_X2:
    return x2 == 0.0 ? 0.0 : x1 / x2;
  case CalculateType::CT_X2_X1:
    return x1 == 0.0 ? 0.0 : x2 / x1;
  case CalculateType::CT_X3:
    return x3;
  case CalculateType::CT_X1_X3:
    return x3 == 0.0 ? 0.0 : x1 / x3;
  case CalculateType::CT_X2_X3:
    return x3 == 0.0 ? 0.0 : x2 / x3;
  case CalculateType::CT_X3_X1:
    return x1 == 0.0 ? 0.0 : x3 / x1;
  case CalculateType::CT_X3_X2:
    return x2 == 0.0 ? 0.0 : x3 / x2;
  case CalculateType::CT_X4:
    return x4;
  case CalculateType::CT_X1_X4:
    return x4 == 0.0 ? 0.0 : x1 / x4;
  case CalculateType::CT_X2_X4:
    return x4 == 0.0 ? 0.0 : x2 / x4;
  case CalculateType::CT_X3_X4:
    return x4 == 0.0 ? 0.0 : x3 / x4;
  case CalculateType::CT_X4_X1:
    return x1 == 0.0 ? 0.0 : x4 / x1;
  case CalculateType::CT_X4_X2:
    return x2 == 0.0 ? 0.0 : x4 / x2;
  case CalculateType::CT_X4_X3:
    return x3 == 0.0 ? 0.0 : x4 / x3;
  }
  return 0.0;
}

uint16_t SignalAnalyzer::baselineFromFlat(const uint16_t *data,
                                          std::size_t size) const {
  if (!data || size == 0)
    return 0;

  std::array<uint16_t, kMaxSamples> flats{};
  std::size_t flatCount = 0;

  const std::size_t stride = 5;
  constexpr uint16_t tolerance = 3;
  for (std::size_t i = 0; i + stride <= size; i += stride) {
    uint16_t minVal = data[i];
    uint16_t maxVal = data[i];
    for (std::size_t j = 1; j < stride; ++j) {
      const uint16_t value = data[i + j];
      minVal = std::min(minVal, value);
      maxVal = std::max(maxVal, value);
    }
    if (static_cast<uint16_t>(maxVal - minVal) <= tolerance &&
        flatCount < flats.size()) {
      const std::size_t mid = i + stride / 2;
      flats[flatCount++] = data[mid];
    }
  }

  if (flatCount == 0)
    return 0;

  auto begin = flats.begin();
  std::nth_element(begin, begin + flatCount / 2, begin + flatCount);
  return flats[flatCount / 2];
}

std::size_t SignalAnalyzer::findHighestPeak(std::size_t l,
                                            std::size_t r) const {
  if (m_rawSize == 0)
    return 0;

  const std::size_t maxIndex = m_rawSize - 1;
  l = clamp_index(l, 0, maxIndex);
  r = clamp_index(r, l, m_rawSize);
  if (l >= r)
    return l;

  std::size_t best = l;
  uint16_t bestValue = m_rawSignal[l];
  for (std::size_t i = l; i < r; ++i) {
    if (m_rawSignal[i] > bestValue) {
      bestValue = m_rawSignal[i];
      best = i;
    }
  }
  return best;
}

double SignalAnalyzer::convolve(std::size_t center, std::size_t radius) const {
  if (m_rawSize == 0)
    return 0.0;

  if (center >= m_rawSize)
    center = m_rawSize - 1;

  const std::size_t kernelRadius = sm_kernel.size() / 2;

  if (radius == 0)
    return static_cast<double>(m_rawSignal[center]);

  if (radius > kernelRadius) {
    const std::size_t left = (center >= radius) ? center - radius : 0;
    const std::size_t right = std::min(center + radius, m_rawSize - 1);
    double sum = 0.0;
    std::size_t count = 0;
    for (std::size_t idx = left; idx <= right; ++idx) {
      sum += static_cast<double>(m_rawSignal[idx]);
      ++count;
    }
    return count > 0 ? (sum / static_cast<double>(count)) : 0.0;
  }

  const std::size_t centerIndex = sm_kernel.size() / 2;
  double sum = 0.0;
  double weight = 0.0;
  for (std::size_t offset = 0; offset <= radius; ++offset) {
    const std::size_t leftIndex = (center >= offset) ? center - offset : 0;
    const std::size_t rightIndex =
        std::min(center + offset, m_rawSize - 1);
    const std::size_t kernelIndex =
        (centerIndex >= offset) ? (centerIndex - offset) : 0;
    const double k = sm_kernel[kernelIndex];
    sum += k * static_cast<double>(m_rawSignal[leftIndex]);
    weight += k;
    if (offset != 0) {
      sum += k * static_cast<double>(m_rawSignal[rightIndex]);
      weight += k;
    }
  }

  return weight > 0.0 ? (sum / weight) : 0.0;
}
