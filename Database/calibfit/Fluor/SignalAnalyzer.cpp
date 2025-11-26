#include "SignalAnalyzer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace {

constexpr double kEps = 1e-12;
// 用于 half-area 卷积的对称核（长度必须为奇数）
constexpr std::array<double, 7> kKernel{
    {0.03, 0.10, 0.20, 0.34, 0.20, 0.10, 0.03}};

// 从左/右边取一小段点做中值，估计“边缘基线”
uint16_t edgeMedian(const uint16_t *data, std::size_t count, bool fromLeft) {
  if (!data || count == 0)
    return 0;

  constexpr std::size_t kEdgeWindow = 32; // 可微调
  const std::size_t len = std::min<std::size_t>(kEdgeWindow, count);

  std::array<uint16_t, kEdgeWindow> buf{};
  if (fromLeft) {
    for (std::size_t i = 0; i < len; ++i)
      buf[i] = data[i];
  } else {
    for (std::size_t i = 0; i < len; ++i)
      buf[i] = data[count - len + i];
  }

  std::sort(buf.begin(), buf.begin() + len);

  if ((len & 1u) != 0u) {
    return buf[len / 2];
  }
  const uint32_t a = buf[len / 2 - 1];
  const uint32_t b = buf[len / 2];
  return static_cast<uint16_t>((a + b) / 2u);
}

} // namespace

SignalAnalyzer::SignalAnalyzer() noexcept : m_algo(PeakAlgor::PCM_Peak) {
  resetSignal();
  resetWindowsRuntime();
}

// === 配置峰信息 ===
void SignalAnalyzer::setPeakInfo(const PeakInfo *peaks,
                                 std::size_t peak_count) {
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

bool SignalAnalyzer::findPeaksOnRawBuffer() {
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

    std::size_t l = std::min<std::size_t>(w.start, m_rawSize - 1);
    std::size_t r = std::min<std::size_t>(w.end, m_rawSize - 1);
    if (l > r)
      std::swap(l, r);

    uint16_t maxVal = 0;
    std::size_t maxIdx = l;

    // 1) 先在窗口内找到最大值
    for (std::size_t i = l; i <= r; ++i) {
      const uint16_t v = m_rawBuffer[i];
      if (i == l || v > maxVal) {
        maxVal = v;
        maxIdx = i;
      }
    }

    // 如果整段数据全是 0，就直接认为没有峰
    if (maxVal == 0) {
      w.peakIndex = 0;
      w.peakValueRaw = 0;
      w.peakValueBL = 0;
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      continue;
    }

    // 2) 处理平顶峰：向左右扩展，把所有等于 maxVal 的点找出来
    std::size_t leftFlat = maxIdx;
    while (leftFlat > l && m_rawBuffer[leftFlat - 1] == maxVal) {
      --leftFlat;
    }

    std::size_t rightFlat = maxIdx;
    while (rightFlat < r && m_rawBuffer[rightFlat + 1] == maxVal) {
      ++rightFlat;
    }

    // 取平顶区间的中心作为最终峰位置
    maxIdx = (leftFlat + rightFlat) / 2;

    // ========= 方案 C：梯度 / 振幅过滤噪声峰 =========
    constexpr std::size_t kGradSpan = 3; // 峰顶左右各看 3 个点
    constexpr uint16_t kMinSlope = 10; // 峰顶相对于左右至少高出 10 AD
    constexpr uint16_t kMinAmplitude = 20; // 峰顶整体振幅至少 20 AD

    std::size_t leftIdx = (maxIdx > kGradSpan) ? (maxIdx - kGradSpan) : l;
    if (leftIdx < l)
      leftIdx = l;

    std::size_t rightIdx = std::min<std::size_t>(maxIdx + kGradSpan, r);

    const uint16_t leftVal = m_rawBuffer[leftIdx];
    const uint16_t rightVal = m_rawBuffer[rightIdx];

    const int leftDiff = static_cast<int>(maxVal) - static_cast<int>(leftVal);
    const int rightDiff = static_cast<int>(maxVal) - static_cast<int>(rightVal);
    const uint16_t amplitude =
        static_cast<uint16_t>(maxVal - std::min<uint16_t>(leftVal, rightVal));

    // 左右都要有明显“上坡 / 下坡”，且总体振幅要够大，否则认为是噪声
    if (leftDiff < static_cast<int>(kMinSlope) ||
        rightDiff < static_cast<int>(kMinSlope) || amplitude < kMinAmplitude) {
      // 标记为“无可靠峰”
      w.peakIndex = 0;
      w.peakValueRaw = 0;
      w.peakValueBL = 0;
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      continue;
    }

    // 通过梯度过滤，认定为有效峰
    w.peakIndex = maxIdx;
    w.peakValueRaw = maxVal;
    w.peakValueBL = 0;
    w.resultRaw = 0.0;
    w.resultBL = 0.0;

    anyPeak = true;
  }

  return anyPeak;
}

// === 找峰Pos：uint8_t 原始字节流版本 ===
bool SignalAnalyzer::findPeaksPos(const uint8_t *samplesRaw,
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

  bool anyPeak = findPeaksOnRawBuffer();

  // 每次重新找位置后，之前的 baseline 配置失效
  m_baseline = 0;
  m_hasBaseline = false;
  m_lastRemoveBL = false;

  return anyPeak;
}

// === 找峰Pos：uint16_t 数组版本（同样支持平顶峰）===
bool SignalAnalyzer::findPeaksPos(const uint16_t *samples, std::size_t count) {
  if (!loadSamples(samples, count))
    return false;

  bool anyPeak = findPeaksOnRawBuffer();

  m_baseline = 0;
  m_hasBaseline = false;
  m_lastRemoveBL = false;

  return anyPeak;
}

// === 计算峰结果 ===
bool SignalAnalyzer::calcPeaksResult(PeakAlgor algo, bool removeBaseline) {
  if (m_rawSize == 0 || m_peakCount == 0)
    return false;

  m_algo = algo;
  m_lastRemoveBL = removeBaseline;

  if (removeBaseline) {
    // === 1) 先根据两端中值判断是否有明显坡度 ===
    const uint16_t baseLeft =
        edgeMedian(m_rawBuffer.data(), m_rawSize, /*fromLeft=*/true);
    const uint16_t baseRight =
        edgeMedian(m_rawBuffer.data(), m_rawSize, /*fromLeft=*/false);

    const uint16_t diff = (baseLeft > baseRight)
                              ? static_cast<uint16_t>(baseLeft - baseRight)
                              : static_cast<uint16_t>(baseRight - baseLeft);

    constexpr uint16_t kSlopeTolerance = 4; // 认为“近似水平”的阈值

    if (diff <= kSlopeTolerance) {
      // ========= 近似水平基线：排除峰区 + 低分位数估计 =========

      // 1) 先算全局 min/max（用于保护）
      uint16_t globalMin = std::numeric_limits<uint16_t>::max();
      uint16_t globalMax = 0;
      for (std::size_t i = 0; i < m_rawSize; ++i) {
        const uint16_t v = m_rawBuffer[i];
        if (v < globalMin)
          globalMin = v;
        if (v > globalMax)
          globalMax = v;
      }

      // 2) 收集“非峰区”的候选样本
      std::vector<uint16_t> candidates;
      candidates.reserve(m_rawSize);

      auto isInPeakRegion = [this](std::size_t idx) -> bool {
        if (idx >= m_rawSize)
          return false;
        // 峰区前后各留 margin，防止吃掉峰肩
        constexpr std::size_t kMargin = 10;
        for (const auto &win : m_windows) {
          if (!win.valid)
            continue;
          std::size_t l = (win.start > kMargin) ? (win.start - kMargin) : 0;
          std::size_t r =
              std::min<std::size_t>(win.end + kMargin, m_rawSize - 1);
          if (idx >= l && idx <= r)
            return true;
        }
        return false;
      };

      for (std::size_t i = 0; i < m_rawSize; ++i) {
        if (isInPeakRegion(i))
          continue; // 不要峰区附近的点
        candidates.push_back(m_rawBuffer[i]);
      }

      // 如果非峰区样本太少，就退化为全局所有点
      if (candidates.size() < 20) {
        candidates.clear();
        candidates.reserve(m_rawSize);
        for (std::size_t i = 0; i < m_rawSize; ++i) {
          candidates.push_back(m_rawBuffer[i]);
        }
      }

      if (candidates.empty()) {
        // 极端情况，实在没得选，就用 globalMin
        m_baseline = globalMin;
        m_hasBaseline = true;
      } else {
        // 3) 使用“较低部分”的分位数作为基线（例如 10% 分位数）
        std::sort(candidates.begin(), candidates.end());
        const std::size_t n = candidates.size();
        std::size_t qIndex =
            static_cast<std::size_t>(static_cast<double>(n) * 0.10);
        if (qIndex >= n)
          qIndex = n - 1;

        uint16_t baseline = candidates[qIndex];

        // 防止分位数太高，接近 globalMax
        if (baseline >
            static_cast<uint16_t>(globalMin + (globalMax - globalMin) / 2u)) {
          baseline =
              static_cast<uint16_t>(globalMin + (globalMax - globalMin) / 4u);
        }

        m_baseline = baseline;
        m_hasBaseline = true;
      }

      // 4) 按基线做去本底（负数截断为 0）
      for (std::size_t i = 0; i < m_rawSize; ++i) {
        const int v =
            static_cast<int>(m_rawBuffer[i]) - static_cast<int>(m_baseline);
        m_blBuffer[i] = static_cast<uint16_t>(v > 0 ? v : 0);
      }

    } else {
      // ========= 有明显坡度：仍然用线性基线 baseLeft -> baseRight =========
      m_baseline =
          static_cast<uint16_t>((static_cast<uint32_t>(baseLeft) + baseRight) /
                                2u); // 给外部一个代表值
      m_hasBaseline = true;

      const std::size_t n = m_rawSize;
      for (std::size_t i = 0; i < n; ++i) {
        const double t =
            (n > 1) ? (static_cast<double>(i) / static_cast<double>(n - 1))
                    : 0.0;
        const double b = static_cast<double>(baseLeft) +
                         (static_cast<double>(baseRight) - baseLeft) * t;

        const int v =
            static_cast<int>(m_rawBuffer[i]) - static_cast<int>(std::lround(b));
        m_blBuffer[i] = static_cast<uint16_t>(v > 0 ? v : 0);
      }
    }

  } else {
    // 不去本底：直接用原始信号
    m_baseline = 0;
    m_hasBaseline = false;
    std::fill(m_blBuffer.begin(), m_blBuffer.end(), 0);
  }

  // === 2) 根据算法计算各峰结果（Raw / 去本底）===

  for (auto &w : m_windows) {
    if (!w.valid)
      continue;
    if (w.peakIndex >= m_rawSize) {
      w.resultRaw = 0.0;
      w.resultBL = 0.0;
      w.peakValueBL = 0;
      continue;
    }

    // Raw 结果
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

    // 去本底结果
    if (removeBaseline && m_hasBaseline) {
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
  if (m_lastRemoveBL) {
    return static_cast<double>(w->peakValueBL);
  }
  return static_cast<double>(w->peakValueRaw);
}

double SignalAnalyzer::peakResultBy(PeakType x) const {
  const Window *w = windowBy(x);
  if (!w)
    return 0.0;

  return m_lastRemoveBL ? w->resultBL : w->resultRaw;
}

void SignalAnalyzer::signalData(uint16_t *&signal, std::size_t &size) {
  size = m_rawSize;
  if (m_lastRemoveBL && m_hasBaseline) {
    signal = m_blBuffer.data();
  } else {
    signal = m_rawBuffer.data();
  }
}

std::size_t SignalAnalyzer::peakNumber() const { return m_peakCount; }

uint16_t SignalAnalyzer::baselineValue() const { return m_baseline; }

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
  m_lastRemoveBL = false;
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

// 只有接近全局最小值的平坦段才会被当成本底
uint16_t SignalAnalyzer::baselineFromFlat(const uint16_t *data,
                                          std::size_t count) {
  if (!data || count == 0)
    return 0;

  // 先求一遍全局 min / max，用于区分“低平本底”和“高平平顶”
  uint16_t globalMin = std::numeric_limits<uint16_t>::max();
  uint16_t globalMax = 0;
  for (std::size_t i = 0; i < count; ++i) {
    const uint16_t v = data[i];
    if (v < globalMin)
      globalMin = v;
    if (v > globalMax)
      globalMax = v;
  }

  constexpr std::size_t kFlatWindow = 10;
  constexpr uint16_t kTolerance = 3;

  std::array<uint16_t, kMaxFlatSamples> flats{};
  std::size_t flatCount = 0;

  // 只有在接近 globalMin 的平坦段才认为是本底
  const uint16_t levelThreshold =
      static_cast<uint16_t>(globalMin + (globalMax - globalMin) / 4u);

  for (std::size_t start = 0; start + kFlatWindow <= count;
       start += kFlatWindow) {
    if (flatCount >= kMaxFlatSamples)
      break;

    std::size_t end = start + kFlatWindow;
    uint16_t minVal = std::numeric_limits<uint16_t>::max();
    uint16_t maxVal = 0;
    for (std::size_t i = start; i < end; ++i) {
      const uint16_t v = data[i];
      if (v < minVal)
        minVal = v;
      if (v > maxVal)
        maxVal = v;
    }

    // 既要平（max-min 小），也要“够低”（接近 globalMin）
    if (static_cast<uint16_t>(maxVal - minVal) <= kTolerance &&
        minVal <= levelThreshold) {
      const std::size_t mid = start + kFlatWindow / 2;
      flats[flatCount++] = data[mid];
    }
  }

  if (flatCount == 0) {
    // 没有明显平坦本底，就退化为前若干点的中值
    flatCount = std::min<std::size_t>(count, kMaxFlatSamples);
    for (std::size_t i = 0; i < flatCount; ++i) {
      flats[i] = data[i];
    }
  }

  std::sort(flats.begin(), flats.begin() + flatCount);
  if (flatCount == 0)
    return 0;

  if ((flatCount & 1u) != 0u) {
    return flats[flatCount / 2];
  }

  const uint32_t a = flats[flatCount / 2 - 1];
  const uint32_t b = flats[flatCount / 2];
  return static_cast<uint16_t>((a + b) / 2u);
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

  std::size_t center =
      (w.peakIndex < m_rawSize) ? w.peakIndex : (m_rawSize - 1);
  const std::size_t radius = w.width / 2;

  std::size_t left = (center > radius) ? (center - radius) : 0;
  std::size_t right = std::min<std::size_t>(center + radius, m_rawSize - 1);

  double sum = 0.0;
  std::size_t count = 0;
  for (std::size_t i = left; i <= right; ++i) {
    sum += sampleAt(i, removeBaseline);
    ++count;
  }

  return (count > 0) ? (sum / static_cast<double>(count)) : 0.0;
}

// 面积算法：以峰位置为中心，在 [center-radius, center+radius] 上做积分
double SignalAnalyzer::areaMethod(const Window &w, bool removeBaseline) const {
  if (m_rawSize == 0)
    return 0.0;

  std::size_t center =
      (w.peakIndex < m_rawSize) ? w.peakIndex : (m_rawSize - 1);
  const std::size_t radius = w.width / 2;

  std::size_t left = (center > radius) ? (center - radius) : 0;
  std::size_t right = std::min<std::size_t>(center + radius, m_rawSize - 1);

  double sum = 0.0;
  for (std::size_t i = left; i <= right; ++i) {
    sum += sampleAt(i, removeBaseline);
  }
  return sum;
}

// half-area 算法：在指定半径内做对称卷积平滑
double SignalAnalyzer::halfAreaMethod(const Window &w,
                                      bool removeBaseline) const {
  if (m_rawSize == 0)
    return 0.0;

  std::size_t center =
      (w.peakIndex < m_rawSize) ? w.peakIndex : (m_rawSize - 1);
  const std::size_t radius = w.width / 2;
  return convolve(center, radius, removeBaseline);
}

double SignalAnalyzer::convolve(std::size_t center, std::size_t radius,
                                bool removeBaseline) const {
  if (m_rawSize == 0)
    return 0.0;
  if (center >= m_rawSize)
    center = m_rawSize - 1;

  const std::size_t kernelRadius = kKernel.size() / 2;

  if (radius == 0) {
    return sampleAt(center, removeBaseline);
  }

  // 半径太大时退化为简单平均
  if (radius > kernelRadius) {
    std::size_t left = (center > radius) ? (center - radius) : 0;
    std::size_t right = std::min<std::size_t>(center + radius, m_rawSize - 1);

    double sum = 0.0;
    std::size_t count = 0;
    for (std::size_t i = left; i <= right; ++i) {
      sum += sampleAt(i, removeBaseline);
      ++count;
    }
    return (count > 0) ? (sum / static_cast<double>(count)) : 0.0;
  }

  const std::size_t centerIndex = kernelRadius;
  double sum = 0.0;
  double weight = 0.0;

  for (std::size_t offset = 0; offset <= radius; ++offset) {
    std::size_t leftIndex = (center > offset) ? (center - offset) : 0;
    std::size_t rightIndex =
        std::min<std::size_t>(center + offset, m_rawSize - 1);

    const std::size_t kernelIndex =
        (centerIndex >= offset) ? (centerIndex - offset) : 0;

    const double k = kKernel[kernelIndex];

    sum += k * sampleAt(leftIndex, removeBaseline);
    weight += k;
    if (offset != 0) {
      sum += k * sampleAt(rightIndex, removeBaseline);
      weight += k;
    }
  }

  return (weight > 0.0) ? (sum / weight) : 0.0;
}
