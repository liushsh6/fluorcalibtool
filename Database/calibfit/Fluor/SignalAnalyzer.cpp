#include "SignalAnalyzer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

static int sm_radius = 3;
static double kEps = 1e-12;
static std::array<double, 7> sm_kernel{{0.03, 0.1, 0.2, 0.34, 0.2, 0.1, 0.03}};

SignalAnalyzer::SignalAnalyzer() noexcept {}

void SignalAnalyzer::setPeakInfo(PeakAlgor algo, const PeakInfo *peaks,
                                 std::size_t peak_count) {
  m_algo = algo;

  for (std::size_t i = 0; i < kMaxPeaks; ++i) {
    m_windows[i] = Window{};  // 重置
  }
  const std::size_t n = (peak_count > kMaxPeaks) ? kMaxPeaks : peak_count;

  for (std::size_t i = 0; i < n; ++i) {
    const PeakInfo &p = peaks[i];
    const std::size_t idx = idxFrom(p.type);
    if (idx >= kMaxPeaks) continue;

    Window &w = m_windows[idx];
    w.active = true;
    w.start = std::min(p.startPos, p.endPos);
    w.end = std::max(p.startPos, p.endPos);
    w.width = (p.number == 0) ? 1u : p.number;
  }
}

bool SignalAnalyzer::findPeaksCalcResult(const uint8_t *samplesRaw,
                                         std::size_t count,
                                         bool removeBaseline) {
  auto sCnt = count / 2;
  if (sCnt > m_samples.size()) return false;

  for (std::size_t i = 0; i < sCnt; ++i) {
    const std::size_t byteIndex = i * 2;
    const uint16_t value = static_cast<uint16_t>(
        (static_cast<uint16_t>(samplesRaw[byteIndex]) << 8) |
        static_cast<uint16_t>(samplesRaw[byteIndex + 1]));
    m_samples[i] = value;
  }

  m_rawSignal = &m_samples[0];

  return findPeaksCalcResult(m_samples.data(), sCnt, removeBaseline);
}

bool SignalAnalyzer::findPeaksCalcResult(const uint16_t *samples,
                                         std::size_t count,
                                         bool removeBaseline) {
  if (!samples || count == 0) return false;

  m_rawSignal = (uint16_t *)samples;
  m_rawSize = count;

  // 基线估计（始终计算一次；结果同时用于“去本底”的那套数值）
  m_baseline = baselineFromFlat(samples, count);
  m_lastRemoveBL = removeBaseline;

  // 逐峰区搜索最高峰并计算结果（两套：raw / BL）
  for (std::size_t i = 0; i < kMaxPeaks; ++i) {
    Window &w = m_windows[i];
    if (!w.active) {
      w.peakIndex = 0;
      w.peakValue = 0;
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      continue;
    }

    // clamp 区间到样本范围；findHighestPeak 接受 [l, r) 语义，因此 r 传入 end+1
    const std::size_t maxIdx = (m_rawSize == 0) ? 0 : (m_rawSize - 1);
    const std::size_t l =
        clamp_index(static_cast<std::size_t>(w.start), 0, maxIdx);
    const std::size_t r_inclusive =
        clamp_index(static_cast<std::size_t>(w.end), 0, maxIdx);
    const std::size_t r_exclusive =
        (r_inclusive < maxIdx) ? (r_inclusive + 1) : m_rawSize;

    w.peakIndex = findHighestPeak(l, r_exclusive);
    w.peakValue = (w.peakIndex < m_rawSize) ? m_rawSignal[w.peakIndex] : 0;

    // 计算三种算法的窗口结果（未去本底 / 去本底）
    switch (m_algo) {
      case PeakAlgor::PCM_Peak:
        w.resultRaw = peakMethod(static_cast<PeakType>(i), w.peakIndex, false);
        w.resultBL = peakMethod(static_cast<PeakType>(i), w.peakIndex, true);
        break;
      case PeakAlgor::PCM_Area:
        w.resultRaw = areaMethod(static_cast<PeakType>(i), w.peakIndex, false);
        w.resultBL = areaMethod(static_cast<PeakType>(i), w.peakIndex, true);
        break;
      case PeakAlgor::PCM_HalfArea:
        w.resultRaw =
            halfAreaMethod(static_cast<PeakType>(i), w.peakIndex, false);
        w.resultBL =
            halfAreaMethod(static_cast<PeakType>(i), w.peakIndex, true);
        break;
      default:
        w.resultRaw = 0.0;
        w.resultBL = 0.0;
        break;
    }
  }

  return true;
}

double SignalAnalyzer::calcFinalResult(PeakType p1, PeakType p2, PeakType p3,
                                       FormulaType formulaType) const {
  const bool useBL = m_lastRemoveBL;  // 采用最近一次计算的“去本底”偏好
  const auto idxP1 = idxFrom(p1);
  const auto idxP2 = idxFrom(p2);
  const auto idxP3 = idxFrom(p3);

  const auto fetch = [&](std::size_t idx) -> double {
    if (idx >= kMaxPeaks) return 0.0;
    const Window &w = m_windows[idx];
    return useBL ? w.resultBL : w.resultRaw;
  };

  const double P1 = fetch(idxP1);
  const double P2 = fetch(idxP2);
  const double P3 = fetch(idxP3);

  switch (formulaType) {
    case FormulaType::P1OverP2:
      return (std::abs(P2) < kEps) ? 0.0 : (P1 / P2);
    case FormulaType::P1Only:
      return P1;
    case FormulaType::P1PlusP2:
      return P1 + P2;
    case FormulaType::P1PlusP2PlusP3:
      return P1 + P2 + P3;
    case FormulaType::P1PlusP2OverP3:
      return (std::abs(P3) < kEps) ? 0.0 : ((P1 + P2) / P3);
    case FormulaType::P1OverP1PlusP2PlusP3: {
      const double denom = P1 + P2 + P3;
      return (std::abs(denom) < kEps) ? 0.0 : (P1 / denom);
    }
    case FormulaType::P1OverP1PlusP2: {
      const double denom = P1 + P2;
      return (std::abs(denom) < kEps) ? 0.0 : (P1 / denom);
    }
    case FormulaType::P1OverP2PlusP3: {
      const double denom = P2 + P3;
      return (std::abs(denom) < kEps) ? 0.0 : (P1 / denom);
    }
    case FormulaType::P1OverP2OverP3:
      if (std::abs(P2) < kEps || std::abs(P3) < kEps) return 0.0;
      return (P1 / P2) / P3;
    default:
      return 0.0;
  }
}

double SignalAnalyzer::peakIndexBy(PeakType x) const {
  const std::size_t i = idxFrom(x);
  if (i >= kMaxPeaks) return 0.0;
  return static_cast<double>(m_windows[i].peakIndex);
}

double SignalAnalyzer::peakValueBy(PeakType x, bool removeBaseline) const {
  const std::size_t i = idxFrom(x);
  if (i >= kMaxPeaks) return 0.0;
  const Window &w = m_windows[i];
  if (!w.active) return 0.0;
  const double raw = static_cast<double>(w.peakValue);
  return removeBaseline ? (raw - static_cast<double>(m_baseline)) : raw;
}

double SignalAnalyzer::peakResultBy(PeakType x, bool removeBaseline) const {
  const std::size_t i = idxFrom(x);
  if (i >= kMaxPeaks) return 0.0;
  const Window &w = m_windows[i];
  return removeBaseline ? w.resultBL : w.resultRaw;
}

uint16_t SignalAnalyzer::baselineFromFlat(const uint16_t *data,
                                          std::size_t size) const {
  if (!data || size == 0) return 0;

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

  if (flatCount == 0) return 0;

  auto begin = flats.begin();
  std::nth_element(begin, begin + flatCount / 2, begin + flatCount);
  return flats[flatCount / 2];
}

std::size_t SignalAnalyzer::findHighestPeak(std::size_t l,
                                            std::size_t r) const {
  if (m_rawSize == 0) return 0;

  const std::size_t maxIndex = m_rawSize - 1;
  l = clamp_index(l, 0, maxIndex);
  r = clamp_index(r, l, m_rawSize);
  if (l >= r) return l;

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

double SignalAnalyzer::peakMethod(PeakType peakType, std::size_t pos,
                                  bool rmBL) const {
  const auto idx = idxFrom(peakType);
  if (idx >= m_windows.size() || m_rawSize == 0) return 0.0;

  const auto &win = m_windows[idx];
  if (!win.active) return 0.0;

  const std::size_t half = win.width / 2;
  const std::size_t left = clamp_index((pos > half) ? (pos - half) : 0u, 0,
                                       (m_rawSize ? m_rawSize - 1 : 0));
  const std::size_t right = clamp_index(
      std::min<std::size_t>(pos + half, (m_rawSize ? m_rawSize - 1 : 0)), left,
      (m_rawSize ? m_rawSize - 1 : 0));
  if (left > right) return 0.0;

  double sum = 0.0;
  const std::size_t count = right - left + 1;
  for (std::size_t i = left; i <= right; ++i) sum += sampleAt(i, rmBL);
  return count > 0 ? (sum / static_cast<double>(count)) : 0.0;
}

double SignalAnalyzer::areaMethod(PeakType peakType, std::size_t pos,
                                  bool rmBL) const {
  const auto idx = idxFrom(peakType);
  if (idx >= m_windows.size() || m_rawSize == 0) return 0.0;

  const auto &win = m_windows[idx];
  if (!win.active) return 0.0;

  const std::size_t half = win.width / 2;
  const std::size_t left = clamp_index((pos > half) ? (pos - half) : 0u, 0,
                                       (m_rawSize ? m_rawSize - 1 : 0));
  const std::size_t right = clamp_index(
      std::min<std::size_t>(pos + half, (m_rawSize ? m_rawSize - 1 : 0)), left,
      (m_rawSize ? m_rawSize - 1 : 0));
  if (left > right) return 0.0;

  double sum = 0.0;
  for (std::size_t i = left; i <= right; ++i) sum += sampleAt(i, rmBL);
  return sum;
}

double SignalAnalyzer::halfAreaMethod(PeakType peakType, std::size_t pos,
                                      bool rmBL) const {
  const auto idx = idxFrom(peakType);
  if (idx >= m_windows.size() || m_rawSize == 0) return 0.0;

  const auto &win = m_windows[idx];
  if (!win.active) return 0.0;

  const std::size_t radius = win.width / 2;
  const std::size_t center =
      std::min<std::size_t>(pos, m_rawSize ? (m_rawSize - 1) : 0);
  return convolve(center, radius, rmBL);
}

double SignalAnalyzer::convolve(std::size_t center, std::size_t radius,
                                bool rmBL) const {
  if (m_rawSize == 0) return 0.0;

  if (center >= m_rawSize) center = m_rawSize - 1;

  const std::size_t kernelRadius = sm_kernel.size() / 2;

  if (radius == 0) return static_cast<double>(m_rawSignal[center]);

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
    const std::size_t rightIndex = std::min(center + offset, m_rawSize - 1);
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
