#include "SignalAnalyzer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>

namespace {

constexpr double kEps = 1e-12;

} // namespace

SignalAnalyzer::SignalAnalyzer() noexcept : m_algo(PeakAlgor::PCM_Peak) {
  resetSignal();
  resetWindowsRuntime();
}

// === 配置峰信息 ===
void SignalAnalyzer::setPeakInfo(const PeakInfo *peaks,
                                 std::size_t peak_count) {
  m_found = m_calculated = false;
  m_config.clear();
  m_rawCalculations = {};
  m_correctedCalculations = {};
  if (peaks)
    m_config.assign(peaks, peaks + std::min(peak_count, kMaxPeaks));
  m_analysis = {};
  // 清空窗口配置
  for (auto &w : m_windows) {
    w = Window{};
  }
  m_peakCount = 0;

  if (!peaks || peak_count == 0)
    return;

  for (std::size_t i = 0; i < peak_count && i < kMaxPeaks; ++i) {
    const PeakInfo &p = peaks[i];
    const std::size_t idx = idxFrom(p.type);
    if (idx >= kMaxPeaks)
      continue;

    Window &w = m_windows[idx];
    w.valid = true;
    w.type = p.type;
    w.start = static_cast<std::size_t>(p.startPos);
    w.end = static_cast<std::size_t>(p.endPos);
    w.width = (p.number == 0u) ? 1u : static_cast<std::size_t>(p.number);

    // 保证 width >= 1 且为奇数，避免两侧不对称
    if (w.width == 0)
      w.width = 1;
    if ((w.width % 2) == 0)
      ++w.width;
  }

  // 统计有效峰数量（按类型去重）
  m_peakCount = 0;
  for (const auto &w : m_windows) {
    if (w.valid)
      ++m_peakCount;
  }

  // 运行时状态清零
  resetWindowsRuntime();
}

// === 信号加载 ===
template <typename T>
bool SignalAnalyzer::loadSamples(const T *src, std::size_t count) {
  resetSignal();

  if (!src || count == 0)
    return false;

  m_rawSize = std::min<std::size_t>(count, kMaxSignalSamples);
  for (std::size_t i = 0; i < m_rawSize; ++i) {
    m_rawBuffer[i] = static_cast<uint16_t>(src[i]);
  }

  return true;
}

bool SignalAnalyzer::loadAndFind(const uint8_t *samplesRaw,
                                 std::size_t byteCount) {
  // 至少要有 2 个字节才能组成一个 16bit 采样
  if (!samplesRaw || byteCount < 2)
    return false;

  // 将 uint8_t 字节流按大端 16bit 组装成 uint16_t 采样
  const std::size_t sampleCnt =
      std::min<std::size_t>(byteCount / 2, kMaxSignalSamples);

  std::array<uint16_t, kMaxSignalSamples> samples{};
  for (std::size_t i = 0; i < sampleCnt; ++i) {
    const std::size_t idx = i * 2;
    samples[i] =
        static_cast<uint16_t>((static_cast<uint16_t>(samplesRaw[idx]) << 8) |
                              static_cast<uint16_t>(samplesRaw[idx + 1]));
  }

  // 把组装好的 16bit 数据加载到内部 m_rawBuffer
  if (!loadSamples(samples.data(), sampleCnt))
    return false;

  // ===== 下面保持和 uint16_t 版本一致的找峰逻辑 =====

  bool anyPeak = false;
  for (auto &w : m_windows) {
    if (!w.valid)
      continue;
    if (m_rawSize == 0) {
      w.peakIndex = 0;
      w.peakValueRaw = 0;
      w.peakValueBL = 0;
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      continue;
    }

    std::size_t l = w.start;
    std::size_t r = w.end;
    if (l > r)
      std::swap(l, r);

    // 搜索区间必须与信号有交集，否则直接判失败
    if (l >= m_rawSize) {
      w.peakIndex = 0;
      w.peakValueRaw = 0;
      w.peakValueBL = 0;
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      return false;
    }
    r = std::min<std::size_t>(r, m_rawSize - 1);

    uint16_t maxVal = 0;
    std::size_t maxIdx = l;
    for (std::size_t i = l; i <= r; ++i) {
      const uint16_t v = m_rawBuffer[i];
      if (i == l || v > maxVal) {
        maxVal = v;
        maxIdx = i;
      }
    }

    w.peakIndex = maxIdx;
    w.peakValueRaw = maxVal;
    w.peakValueBL = 0;
    w.resultRaw = 0.0;
    w.resultBL = 0.0;

    anyPeak = true;
  }

  // 每次重新找位置后，之前的 baseline 配置失效
  m_baseline = 0;
  m_hasBaseline = false;

  return anyPeak;
}

bool SignalAnalyzer::loadAndFind(const uint16_t *samples, std::size_t count) {
  if (!loadSamples(samples, count))
    return false;

  bool anyPeak = false;
  for (auto &w : m_windows) {
    if (!w.valid)
      continue;
    if (m_rawSize == 0) {
      w.peakIndex = 0;
      w.peakValueRaw = 0;
      w.peakValueBL = 0;
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      continue;
    }

    std::size_t l = w.start;
    std::size_t r = w.end;
    if (l > r)
      std::swap(l, r);

    // 搜索区间必须与信号有交集，否则直接判失败
    if (l >= m_rawSize) {
      w.peakIndex = 0;
      w.peakValueRaw = 0;
      w.peakValueBL = 0;
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      return false;
    }
    r = std::min<std::size_t>(r, m_rawSize - 1);

    uint16_t maxVal = 0;
    std::size_t maxIdx = l;
    for (std::size_t i = l; i <= r; ++i) {
      const uint16_t v = m_rawBuffer[i];
      if (i == l || v > maxVal) {
        maxVal = v;
        maxIdx = i;
      }
    }

    w.peakIndex = maxIdx;
    w.peakValueRaw = maxVal;
    w.peakValueBL = 0;
    w.resultRaw = 0.0;
    w.resultBL = 0.0;

    anyPeak = true;
  }

  m_baseline = 0;
  m_hasBaseline = false;

  return anyPeak;
}

// === 计算峰结果 ===
bool SignalAnalyzer::computeOriginal(PeakAlgor algo, bool removeBaseline) {
  if (m_rawSize == 0 || m_peakCount == 0)
    return false;

  switch (algo) {
  case PeakAlgor::PCM_Peak:
  case PeakAlgor::PCM_Area:
  case PeakAlgor::PCM_HalfArea:
    m_algo = algo;
    break;
  default:
    m_algo = PeakAlgor::PCM_Peak;
    break;
  }

  // 1) 去本底缓冲：默认全部为 0（区间外显示为 0）
  std::fill(m_blBuffer.begin(), m_blBuffer.end(), 0);

  m_baseline = 0;
  m_hasBaseline = removeBaseline;

  if (removeBaseline) {
    for (auto &w : m_windows) {
      if (!w.valid)
        continue;

      std::size_t l = w.start, r = w.end;
      if (l > r)
        std::swap(l, r);
      if (l >= m_rawSize) {
        w.baseline = 0;
        w.hasBaseline = false;
        continue;
      }
      r = std::min<std::size_t>(r, m_rawSize - 1);

      const std::size_t len = (r >= l) ? (r - l + 1) : 0;
      if (len == 0) {
        w.baseline = 0;
        w.hasBaseline = false;
        continue;
      }

      const uint16_t B = baselineFromFlat(m_rawBuffer.data() + l, len);
      w.baseline = B;
      w.hasBaseline = true;

      for (std::size_t i = l; i <= r; ++i) {
        const int v = static_cast<int>(m_rawBuffer[i]) - static_cast<int>(B);
        m_blBuffer[i] = static_cast<uint16_t>(v > 0 ? v : 0);
        m_appliedBaselines[i] = B;
        m_baselineOwners[i] = static_cast<int>(w.type);
      }
    }
  } else {
    for (auto &w : m_windows) {
      w.baseline = 0;
      w.hasBaseline = false;
    }
  }

  // 3) 根据算法计算各峰结果（Raw / 去本底）
  for (auto &w : m_windows) {
    if (!w.valid)
      continue;

    if (w.peakIndex >= m_rawSize) {
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      w.peakValueBL = 0;
      continue;
    }

    // Raw
    switch (m_algo) {
    case PeakAlgor::PCM_Peak:
      w.resultRaw = peakMethod(w, /*removeBaseline=*/false);
      break;
    case PeakAlgor::PCM_Area:
      w.resultRaw = areaMethod(w, /*removeBaseline=*/false);
      break;
    case PeakAlgor::PCM_HalfArea:
      w.resultRaw = halfAreaMethod(w, /*removeBaseline=*/false);
      break;
    default:
      w.resultRaw = 0.0;
      break;
    }

    // 去本底（注意：现在是“窗口级本底”，因此以 w.hasBaseline 为准）
    if (removeBaseline && m_hasBaseline && w.hasBaseline) {
      switch (m_algo) {
      case PeakAlgor::PCM_Peak:
        w.resultBL = peakMethod(w, /*removeBaseline=*/true);
        break;
      case PeakAlgor::PCM_Area:
        w.resultBL = areaMethod(w, /*removeBaseline=*/true);
        break;
      case PeakAlgor::PCM_HalfArea:
        w.resultBL = halfAreaMethod(w, /*removeBaseline=*/true);
        break;
      default:
        w.resultBL = 0.0;
        break;
      }

      w.peakValueBL = static_cast<uint16_t>(
          std::max<double>(0.0, sampleAt(w.peakIndex, true)));
    } else {
      w.resultBL = w.resultRaw;
      w.peakValueBL = w.peakValueRaw;
    }
  }

  return true;
}

// === 公式计算 ===
double SignalAnalyzer::calcFinalResult(PeakType p1, PeakType p2, PeakType p3,
                                       FormulaType formulaType) const {
  const double P1 = peakResultBy(p1);
  const double P2 = peakResultBy(p2);
  const double P3 = peakResultBy(p3);

  switch (formulaType) {
  case FormulaType::P1OverP2:
    return (std::fabs(P2) < kEps) ? 0.0 : (P1 / P2);
  case FormulaType::P1Only:
    return P1;
  case FormulaType::P1PlusP2:
    return P1 + P2;
  case FormulaType::P1PlusP2PlusP3:
    return P1 + P2 + P3;
  case FormulaType::P1PlusP2OverP3:
    return (std::fabs(P3) < kEps) ? 0.0 : ((P1 + P2) / P3);
  case FormulaType::P1OverP1PlusP2PlusP3: {
    const double denom = P1 + P2 + P3;
    return (std::fabs(denom) < kEps) ? 0.0 : (P1 / denom);
  }
  case FormulaType::P1OverP1PlusP2: {
    const double denom = P1 + P2;
    return (std::fabs(denom) < kEps) ? 0.0 : (P1 / denom);
  }
  case FormulaType::P1OverP2PlusP3: {
    const double denom = P2 + P3;
    return (std::fabs(denom) < kEps) ? 0.0 : (P1 / denom);
  }
  case FormulaType::P1OverP2OverP3: {
    if (std::fabs(P2) < kEps || std::fabs(P3) < kEps)
      return 0.0;
    return (P1 / P2) / P3;
  }
  default:
    break;
  }

  return 0.0;
}

// === 查询接口 ===
double SignalAnalyzer::peakIndexBy(PeakType x) const {
  const Window *w = windowBy(x);
  if (!w)
    return 0.0;
  return static_cast<double>(w->peakIndex);
}

double SignalAnalyzer::peakValueBy(PeakType x) const {
  const Window *w = windowBy(x);
  if (!w)
    return 0.0;

  // “峰值”随最近一次 removeBaseline 而变化
  if (m_hasBaseline) {
    return static_cast<double>(w->peakValueBL);
  }
  return static_cast<double>(w->peakValueRaw);
}

uint16_t SignalAnalyzer::peakRawValueBy(PeakType x) const {
  const Window *w = windowBy(x);
  return w ? w->peakValueRaw : 0;
}

double SignalAnalyzer::peakResultBy(PeakType x) const {
  const Window *w = windowBy(x);
  if (!w)
    return 0.0;

  return m_hasBaseline ? w->resultBL : w->resultRaw;
}

uint16_t SignalAnalyzer::baselineValueBy(PeakType x) const {
  const Window *w = windowBy(x);
  if (!w || !w->hasBaseline)
    return 0;
  return w->baseline;
}

// === 私有工具 ===
std::size_t SignalAnalyzer::idxFrom(PeakType t) {
  return static_cast<std::size_t>(t);
}

SignalAnalyzer::Window *SignalAnalyzer::windowBy(PeakType t) {
  const std::size_t idx = idxFrom(t);
  if (idx >= m_windows.size())
    return nullptr;
  Window &w = m_windows[idx];
  return w.valid ? &w : nullptr;
}

const SignalAnalyzer::Window *SignalAnalyzer::windowBy(PeakType t) const {
  const std::size_t idx = idxFrom(t);
  if (idx >= m_windows.size())
    return nullptr;
  const Window &w = m_windows[idx];
  return w.valid ? &w : nullptr;
}

void SignalAnalyzer::resetSignal() {
  m_rawSize = 0;
  std::fill(m_rawBuffer.begin(), m_rawBuffer.end(), 0);
  std::fill(m_blBuffer.begin(), m_blBuffer.end(), 0);
  m_baseline = 0;
  m_hasBaseline = false;
  m_rawCalculations = {};
  m_correctedCalculations = {};
  m_appliedBaselines.fill(0);
  m_baselineOwners.fill(-1);
}

void SignalAnalyzer::resetWindowsRuntime() {
  for (auto &w : m_windows) {
    w.peakIndex = 0;
    w.peakValueRaw = 0;
    w.peakValueBL = 0;
    w.resultRaw = 0.0;
    w.resultBL = 0.0;
  }
}

uint16_t SignalAnalyzer::baselineFromFlat(const uint16_t *data,
                                          std::size_t count) {
  if (!data || count == 0)
    return 0;

  const std::size_t n = count;

  // 把整条曲线拷贝一份出来做统计，不影响原始数据
  std::vector<uint16_t> buf;
  buf.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    buf.push_back(data[i]);
  }

  std::sort(buf.begin(), buf.end());

  // 点数太少时，直接用全局中位数
  if (n <= 20) {
    const std::size_t mid = n / 2;
    if (n & 1u) {
      return buf[mid];
    } else {
      const uint32_t a = buf[mid - 1];
      const uint32_t b = buf[mid];
      return static_cast<uint16_t>((a + b) / 2u);
    }
  }

  // 取强度分布的 5% ~ 25% 作为“本底候选带”
  std::size_t lo = static_cast<std::size_t>(n * 0.05);
  std::size_t hi = static_cast<std::size_t>(n * 0.25);

  // 防止区间太窄或数值异常
  if (hi <= lo + 2) {
    lo = 0;
    hi = n;
  }
  if (hi > n)
    hi = n;

  const std::size_t len = hi - lo;
  const std::size_t mid = lo + len / 2;

  // 对候选区间取中位数
  if (len & 1u) {
    return buf[mid];
  } else {
    const uint32_t a = buf[mid - 1];
    const uint32_t b = buf[mid];
    return static_cast<uint16_t>((a + b) / 2u);
  }
}

double SignalAnalyzer::sampleAt(std::size_t index, bool removeBaseline) const {
  if (m_rawSize == 0)
    return 0.0;
  if (index >= m_rawSize)
    index = m_rawSize - 1;

  if (removeBaseline && m_hasBaseline) {
    return static_cast<double>(m_blBuffer[index]);
  }
  return static_cast<double>(m_rawBuffer[index]);
}

// 简单峰值算法：以峰位置为中心，在 [center-radius, center+radius] 上做平均
double SignalAnalyzer::peakMethod(const Window &w, bool removeBaseline) const {
  if (m_rawSize == 0)
    return 0.0;
  const std::size_t center =
      w.peakIndex < m_rawSize ? w.peakIndex : m_rawSize - 1;
  const std::size_t radius = w.width / 2;
  auto &c = calculationFor(w, removeBaseline);
  c = {};
  c.executed = true;
  c.left = center > radius ? center - radius : 0;
  c.right = std::min<std::size_t>(center + radius, m_rawSize - 1);
  double sum = 0;
  std::size_t count = 0;
  for (auto i = c.left; i <= c.right; ++i) {
    const double value = sampleAt(i, removeBaseline);
    sum += value;
    ++count;
    c.samples.push_back(value);
  }
  c.sum = sum;
  c.divisor = double(count);
  c.result = count > 0 ? sum / double(count) : 0.0;
  for (double value : c.samples)
    c.contributions.push_back(value / c.divisor);
  return c.result;
}

// 面积算法：以峰位置为中心，在 [center-radius, center+radius] 上做积分
double SignalAnalyzer::areaMethod(const Window &w, bool removeBaseline) const {
  if (m_rawSize == 0)
    return 0.0;
  const std::size_t center =
      w.peakIndex < m_rawSize ? w.peakIndex : m_rawSize - 1;
  const std::size_t radius = w.width / 2;
  auto &c = calculationFor(w, removeBaseline);
  c = {};
  c.executed = true;
  c.left = center > radius ? center - radius : 0;
  c.right = std::min<std::size_t>(center + radius, m_rawSize - 1);
  double sum = 0;
  for (auto i = c.left; i <= c.right; ++i) {
    const double value = sampleAt(i, removeBaseline);
    sum += value;
    c.samples.push_back(value);
    c.contributions.push_back(value);
  }
  c.sum = c.result = sum;
  return sum;
}

// half-area 算法：在窗口内取峰顶半高以上的面积
double SignalAnalyzer::halfAreaMethod(const Window &w,
                                      bool removeBaseline) const {
  if (m_rawSize == 0)
    return 0.0;

  const std::size_t center =
      (w.peakIndex < m_rawSize) ? w.peakIndex : (m_rawSize - 1);
  const std::size_t radius = w.width / 2;

  std::size_t left = (center > radius) ? (center - radius) : 0;
  std::size_t right = std::min<std::size_t>(center + radius, m_rawSize - 1);

  auto &c = calculationFor(w, removeBaseline);
  c = {};
  c.executed = true;
  c.left = left;
  c.right = right;
  c.contributions.assign(right - left + 1, 0.0);
  for (auto i = left; i <= right; ++i)
    c.samples.push_back(sampleAt(i, removeBaseline));

  auto sample = [&](std::size_t idx) { return sampleAt(idx, removeBaseline); };

  // 基线用去本底后曲线的 0，或 Raw 下的窗口基线
  double baseLevel = 0.0;
  if (!removeBaseline && w.hasBaseline)
    baseLevel = static_cast<double>(w.baseline);

  // 1) 找窗口内最大值位置
  double maxVal = sample(left);
  std::size_t maxIdx = left;
  for (std::size_t i = left; i <= right; ++i) {
    const double v = sample(i);
    if (v > maxVal) {
      maxVal = v;
      maxIdx = i;
    }
  }

  c.baselineLevel = baseLevel;
  c.maximum = maxVal;
  c.maximumIndex = maxIdx;
  if (maxVal <= baseLevel + kEps) {
    c.result = 0.0;
    return 0.0;
  }

  // 2) 半高阈值
  const double halfThr = baseLevel + (maxVal - baseLevel) * 0.5;
  c.halfThreshold = halfThr;

  // 3) 以 maxIdx 为中心，扩展出连续的 >= halfThr 区间
  std::size_t segL = maxIdx;
  while (segL > left) {
    const double v = sample(segL - 1);
    if (v < halfThr)
      break;
    --segL;
  }

  std::size_t segR = maxIdx;
  while (segR < right) {
    const double v = sample(segR + 1);
    if (v < halfThr)
      break;
    ++segR;
  }

  c.segmentLeft = segL;
  c.segmentRight = segR;
  c.hasHalfSegment = true;

  // 4) 只取“半高以上”的面积
  double area = 0.0;
  for (std::size_t i = segL; i <= segR; ++i) {
    const double v = sample(i);
    if (v > halfThr) {
      area += (v - halfThr);
      c.contributions[i - left] = v - halfThr;
    }
  }

  c.sum = c.result = area;
  return area;
}

PeakCalculation &SignalAnalyzer::calculationFor(const Window &w,
                                                bool corrected) const {
  return corrected ? m_correctedCalculations[idxFrom(w.type)]
                   : m_rawCalculations[idxFrom(w.type)];
}

bool SignalAnalyzer::findPeaksPos(const uint8_t *samples, std::size_t count) {
  resetSignal();
  m_calculated = false;
  m_found = loadAndFind(samples, count);
  capture(m_found, m_found                 ? ""
                   : count < 2 || !samples ? "invalid_byte_count"
                                           : "invalid_search_range");
  return m_found;
}
bool SignalAnalyzer::findPeaksPos(const uint16_t *samples, std::size_t count) {
  resetSignal();
  m_calculated = false;
  m_found = loadAndFind(samples, count);
  capture(m_found, m_found              ? ""
                   : !count || !samples ? "invalid_sample_count"
                                        : "invalid_search_range");
  return m_found;
}
bool SignalAnalyzer::calcPeaksResult(PeakAlgor algorithm, bool removeBaseline) {
  m_rawCalculations = {};
  m_correctedCalculations = {};
  m_appliedBaselines.fill(0);
  m_baselineOwners.fill(-1);
  // 与原计算入口一致：已有波形和峰配置即可计算，找峰状态仅用于诊断。
  if (m_rawSize == 0 || m_peakCount == 0) {
    m_calculated = false;
    m_analysis.complete = false;
    m_analysis.algorithm = algorithm;
    m_analysis.removeBaseline = removeBaseline;
    m_analysis.correctedSignal.clear();
    m_analysis.appliedBaselines.clear();
    m_analysis.baselineOwners.clear();
    for (auto &peak : m_analysis.peaks) {
      peak.raw = {};
      peak.corrected = {};
      peak.calculated = false;
    }
    return false;
  }
  m_calculated = computeOriginal(algorithm, removeBaseline);
  capture(m_calculated, m_calculated ? "" : "not_calculated");
  return m_calculated;
}

void SignalAnalyzer::capture(bool success, const std::string &error) {
  m_analysis = {};
  m_analysis.algorithm = m_algo;
  m_analysis.removeBaseline = m_hasBaseline;
  m_analysis.complete = success && m_calculated;
  m_analysis.error = error;
  m_analysis.raw.assign(m_rawBuffer.begin(), m_rawBuffer.begin() + m_rawSize);
  if (m_hasBaseline) {
    m_analysis.correctedSignal.assign(m_blBuffer.begin(),
                                      m_blBuffer.begin() + m_rawSize);
    m_analysis.appliedBaselines.assign(m_appliedBaselines.begin(),
                                       m_appliedBaselines.begin() + m_rawSize);
    m_analysis.baselineOwners.assign(m_baselineOwners.begin(),
                                     m_baselineOwners.begin() + m_rawSize);
  }
  for (const auto &w : m_windows) {
    if (!w.valid)
      continue;
    PeakAnalysis p;
    for (const auto &config : m_config)
      if (config.type == w.type)
        p.config = config;
    p.searchLeft = std::min(w.start, w.end);
    p.searchRight =
        m_rawSize ? std::min(std::max(w.start, w.end), m_rawSize - 1) : 0;
    p.effectiveWidth = w.width;
    p.peakIndex = w.peakIndex;
    p.peakRaw = w.peakValueRaw;
    p.peakCorrected = w.peakValueBL;
    p.baseline = m_calculated && w.hasBaseline ? w.baseline : 0;
    p.raw = m_rawCalculations[idxFrom(w.type)];
    p.corrected = m_correctedCalculations[idxFrom(w.type)];
    if (m_calculated && m_hasBaseline && !w.hasBaseline && p.raw.executed) {
      p.corrected = p.raw;
      p.corrected.usesRawFallback = true;
    }
    p.calculated = m_calculated && p.raw.executed;
    if (!success)
      p.error = error;
    else if (!p.calculated)
      p.error = "not_calculated";
    if (m_calculated && w.hasBaseline) {
      const auto n = p.searchRight - p.searchLeft + 1;
      p.sortedIndices.resize(n);
      std::iota(p.sortedIndices.begin(), p.sortedIndices.end(), p.searchLeft);
      std::stable_sort(
          p.sortedIndices.begin(), p.sortedIndices.end(),
          [this](auto a, auto b) { return m_rawBuffer[a] < m_rawBuffer[b]; });
      p.candidateBegin = n <= 20 ? 0 : std::size_t(n * 0.05);
      p.candidateEnd = n <= 20 ? n : std::size_t(n * 0.25);
      if (n > 20 && p.candidateEnd <= p.candidateBegin + 2) {
        p.candidateBegin = 0;
        p.candidateEnd = n;
      }
      const auto length = p.candidateEnd - p.candidateBegin;
      p.medianLow = p.candidateBegin + (length - 1) / 2;
      p.medianHigh = p.candidateBegin + length / 2;
    }
    m_analysis.peaks.push_back(std::move(p));
  }
}

FormulaCalculation SignalAnalyzer::evaluateFormula(PeakType p1, PeakType p2,
                                                   PeakType p3,
                                                   FormulaType type) const {
  FormulaCalculation f;
  f.type = type;
  f.peaks = {{p1, p2, p3}};
  if (!m_calculated) {
    f.error = "not_calculated";
    return f;
  }
  f.result = calcFinalResult(p1, p2, p3, type);
  if (type >= FormulaType::Count) {
    f.error = "invalid_formula";
    return f;
  }
  f.used = {{true, type != FormulaType::P1Only,
             type == FormulaType::P1PlusP2PlusP3 ||
                 type == FormulaType::P1PlusP2OverP3 ||
                 type == FormulaType::P1OverP1PlusP2PlusP3 ||
                 type == FormulaType::P1OverP2PlusP3 ||
                 type == FormulaType::P1OverP2OverP3}};
  for (std::size_t i = 0; i < 3; ++i) {
    if (!f.used[i])
      continue;
    f.inputs[i] = peakResultBy(f.peaks[i]);
    if (!windowBy(f.peaks[i]))
      f.error = "missing_or_invalid_peak";
  }
  const double a = f.inputs[0], b = f.used[1] ? f.inputs[1] : 0,
               c = f.used[2] ? f.inputs[2] : 0;
  f.denominator = 1;
  switch (type) {
  case FormulaType::P1Only:
    f.numerator = a;
    break;
  case FormulaType::P1PlusP2:
    f.numerator = a + b;
    break;
  case FormulaType::P1PlusP2PlusP3:
    f.numerator = a + b + c;
    break;
  case FormulaType::P1OverP2:
    f.numerator = a;
    f.denominator = b;
    break;
  case FormulaType::P1PlusP2OverP3:
    f.numerator = a + b;
    f.denominator = c;
    break;
  case FormulaType::P1OverP1PlusP2PlusP3:
    f.numerator = a;
    f.denominator = a + b + c;
    break;
  case FormulaType::P1OverP1PlusP2:
    f.numerator = a;
    f.denominator = a + b;
    break;
  case FormulaType::P1OverP2PlusP3:
    f.numerator = a;
    f.denominator = b + c;
    break;
  case FormulaType::P1OverP2OverP3:
    f.numerator = a;
    f.denominator = b;
    f.secondDenominator = c;
    break;
  default:
    break;
  }
  if (std::abs(f.denominator) < 1e-12 ||
      (type == FormulaType::P1OverP2OverP3 && std::abs(c) < 1e-12)) {
    if (f.error.empty())
      f.error = "zero_denominator";
  } else {
    f.intermediate = f.numerator / f.denominator;
  }
  return f;
}
