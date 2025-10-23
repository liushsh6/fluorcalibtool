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

std::vector<uint16_t>
SignalAnalyzer::findPeaks(const uint16_t *samples, std::size_t count,
                          bool removeBaseline) {
  m_peaks.clear();
  if (!samples || count == 0)
    return m_peaks;

  m_rawSignal.assign(samples, samples + count);
  m_maxSignal = 0;
  for (auto value : m_rawSignal)
    m_maxSignal = std::max(m_maxSignal, value);

  if (removeBaseline) {
    m_baseLine = baselineFromFlat(m_rawSignal);
    for (auto &value : m_rawSignal) {
      value = (value > m_baseLine) ? (value - m_baseLine) : 0;
    }
  } else {
    m_baseLine = 0.0;
  }

  for (std::size_t i = 0; i < m_windows.size(); ++i) {
    const auto &win = m_windows[i];
    if (!win.active)
      continue;
    std::size_t start = clamp_index(win.start, 0, m_rawSignal.size());
    std::size_t end = clamp_index(win.end, start, m_rawSignal.size());
    m_peaks.push_back(static_cast<uint16_t>(findHighestPeak(start, end)));
  }

  return m_peaks;
}

std::vector<uint16_t>
SignalAnalyzer::findPeaks(const std::vector<uint16_t> &samples,
                          bool removeBaseline) {
  return findPeaks(samples.data(), samples.size(), removeBaseline);
}

std::vector<uint16_t>
SignalAnalyzer::findPeaksBytes(const uint8_t *rawBytes, std::size_t byteCount,
                               bool removeBaseline) {
  m_peaks.clear();
  if (!rawBytes || byteCount < 4 || (byteCount & 1))
    return m_peaks;

  const std::size_t sampleCount = byteCount / 2;
  if (sampleCount <= 2)
    return m_peaks;

  m_rawSignal.resize(sampleCount - 2);
  m_maxSignal = 0;
  for (std::size_t i = 0; i < m_rawSignal.size(); ++i) {
    const std::size_t byteIndex = (i + 2) * 2;
    const uint16_t value = static_cast<uint16_t>(
        (static_cast<uint16_t>(rawBytes[byteIndex]) << 8) |
        static_cast<uint16_t>(rawBytes[byteIndex + 1]));
    m_rawSignal[i] = value;
    m_maxSignal = std::max<uint16_t>(m_maxSignal, value);
  }

  if (removeBaseline) {
    m_baseLine = baselineFromFlat(m_rawSignal);
    for (auto &value : m_rawSignal) {
      value = (value > m_baseLine) ? (value - m_baseLine) : 0;
    }
  } else {
    m_baseLine = 0.0;
  }

  for (std::size_t i = 0; i < m_windows.size(); ++i) {
    const auto &win = m_windows[i];
    if (!win.active)
      continue;
    std::size_t start = clamp_index(win.start, 0, m_rawSignal.size());
    std::size_t end = clamp_index(win.end, start, m_rawSignal.size());
    m_peaks.push_back(static_cast<uint16_t>(findHighestPeak(start, end)));
  }

  return m_peaks;
}

std::vector<double> SignalAnalyzer::calcPeakResult(PeakAlgor algo) {
  auto safeVal = [&](PeakType type, std::size_t idx) -> double {
    if (idx >= m_peaks.size())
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

  return {m_x1, m_x2, m_x3, m_x4};
}

double SignalAnalyzer::calcFinalResult(CalculateType calcType) {
  return calcResult(calcType, m_x1, m_x2, m_x3, m_x4);
}

std::vector<double> SignalAnalyzer::calcFinalResultAll() {
  std::vector<double> rst(16, 0.0);
  rst[0] = m_x1;
  rst[1] = m_x2;
  rst[2] = m_x1 / (m_x2 == 0.0 ? 1.0 : m_x2);
  rst[3] = m_x2 / (m_x1 == 0.0 ? 1.0 : m_x1);
  rst[4] = m_x3;
  rst[5] = m_x1 / (m_x3 == 0.0 ? 1.0 : m_x3);
  rst[6] = m_x3 / (m_x1 == 0.0 ? 1.0 : m_x1);
  rst[7] = m_x2 / (m_x3 == 0.0 ? 1.0 : m_x3);
  rst[8] = m_x3 / (m_x2 == 0.0 ? 1.0 : m_x2);
  rst[9] = m_x4;
  rst[10] = m_x1 / (m_x4 == 0.0 ? 1.0 : m_x4);
  rst[11] = m_x2 / (m_x4 == 0.0 ? 1.0 : m_x4);
  rst[12] = m_x3 / (m_x4 == 0.0 ? 1.0 : m_x4);
  rst[13] = m_x4 / (m_x1 == 0.0 ? 1.0 : m_x1);
  rst[14] = m_x4 / (m_x2 == 0.0 ? 1.0 : m_x2);
  rst[15] = m_x4 / (m_x3 == 0.0 ? 1.0 : m_x3);
  return rst;
}

double SignalAnalyzer::peakMethod(PeakType peakType, std::size_t pos) const {
  const auto idx = static_cast<std::size_t>(peakType);
  if (idx >= m_windows.size())
    return 0.0;
  const auto &win = m_windows[idx];
  if (!win.active || m_rawSignal.empty())
    return 0.0;

  const std::size_t left = clamp_index(
      (pos > win.width / 2) ? (pos - win.width / 2) : 0u, 0,
      m_rawSignal.size() ? m_rawSignal.size() - 1 : 0);
  const std::size_t right = clamp_index(
      std::min<std::size_t>(pos + win.width / 2, m_rawSignal.size() - 1), left,
      m_rawSignal.size() - 1);

  if (left > right)
    return 0.0;

  double sum = 0.0;
  for (std::size_t i = left; i <= right; ++i)
    sum += m_rawSignal[i];

  const double count = static_cast<double>(right - left + 1);
  return count > 0.0 ? (sum / count) : 0.0;
}

double SignalAnalyzer::areaMethod(PeakType peakType, std::size_t pos) const {
  const auto idx = static_cast<std::size_t>(peakType);
  if (idx >= m_windows.size())
    return 0.0;
  const auto &win = m_windows[idx];
  if (!win.active || m_rawSignal.empty())
    return 0.0;

  const std::size_t left = clamp_index(
      (pos > win.width / 2) ? (pos - win.width / 2) : 0u, 0,
      m_rawSignal.size() ? m_rawSignal.size() - 1 : 0);
  const std::size_t right = clamp_index(
      std::min<std::size_t>(pos + win.width / 2, m_rawSignal.size() - 1), left,
      m_rawSignal.size() - 1);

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
  if (!win.active || m_rawSignal.empty())
    return 0.0;

  const std::size_t radius = win.width / 2;
  return convolve(pos, radius);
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

uint16_t
SignalAnalyzer::baselineFromFlat(const std::vector<uint16_t> &signal) const {
  if (signal.empty())
    return 0;

  std::vector<uint16_t> flats;
  flats.reserve(signal.size());

  const std::size_t stride = 5;
  for (std::size_t i = 0; i + stride < signal.size(); i += stride) {
    bool monotonic = true;
    for (std::size_t j = 1; j < stride; ++j) {
      if (signal[i + j] != signal[i + j - 1]) {
        monotonic = false;
        break;
      }
    }
    if (monotonic)
      flats.push_back(signal[i]);
  }

  if (flats.empty())
    return 0;

  std::nth_element(flats.begin(), flats.begin() + flats.size() / 2, flats.end());
  return flats[flats.size() / 2];
}

std::size_t SignalAnalyzer::findHighestPeak(std::size_t l,
                                            std::size_t r) const {
  l = clamp_index(l, 0, m_rawSignal.size());
  r = clamp_index(r, l, m_rawSignal.size());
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
  if (m_rawSignal.empty())
    return 0.0;

  double sum = 0.0;
  double weight = 0.0;
  const std::size_t kernelSize = sm_kernel.size();
  const std::size_t radiusClamped = std::min<std::size_t>(radius, kernelSize / 2);

  for (std::size_t offset = 0; offset <= radiusClamped; ++offset) {
    const std::size_t leftIndex = (center >= offset) ? center - offset : 0;
    const std::size_t rightIndex =
        std::min(center + offset, m_rawSignal.size() - 1);
    const double k = sm_kernel[offset];
    sum += k * static_cast<double>(m_rawSignal[leftIndex]);
    weight += k;
    if (offset != 0) {
      sum += k * static_cast<double>(m_rawSignal[rightIndex]);
      weight += k;
    }
  }

  return weight > 0.0 ? (sum / weight) : 0.0;
}

