#pragma once

#include <array>

#include "PoDef.h"
#include "item.pb.h"

const std::size_t kMaxPeaks = 4;
const std::size_t kMaxSamples = 600;

struct PeakInfo {
  PeakType type;      // X1~X4
  uint32_t startPos;  // 起始位（含）
  uint32_t endPos;    // 结束位（含）
  uint32_t number;    // 窗口宽度/取值数量（>=1）
};

class SignalAnalyzer {
 public:
  SignalAnalyzer() noexcept;

  // === 配置峰信息 ===
  void setPeakInfo(PeakAlgor algo, const PeakInfo *peaks,
                   std::size_t peak_count);

  // === 主流程 ===
  // 1) 根据区间找“最高峰”索引
  // 2) 基线 B：若 removeBaseline=true 则用平坦段估计 B，否则 B=0
  // 3) 应用峰值算法，得到每个区间的结果
  bool findPeaksCalcResult(const uint8_t *samplesRaw, std::size_t count,
                           bool removeBaseline = false);
  bool findPeaksCalcResult(const uint16_t *samples, std::size_t count,
                           bool removeBaseline = false);

  // === 公式计算：Pn <- 指定的三个峰（X1~X4任意映射） ===
  double calcFinalResult(PeakType p1, PeakType p2, PeakType p3,
                         FormulaType formulaType) const;

  // === 查询单峰信息（已在 findPeaksCalcResult 后）===
  // 索引与峰值不受“去本底”影响；结果可按需选择是否去本底
  // std::size_t peakNumber();
  double peakIndexBy(PeakType x) const;
  double peakValueBy(PeakType x, bool removeBaseline = false) const;
  double peakResultBy(PeakType x, bool removeBaseline = false) const;

  void signalData(uint16_t *&signal, std::size_t &size) {
    size = m_rawSize;
    signal = m_rawSignal;
  }

 private:
  struct Window {
    bool active = false;
    uint32_t start = 0;  // 含
    uint32_t end = 0;    // 含
    uint32_t width = 1;  // 取值数量（窗口宽度）

    // 计算产物
    std::size_t peakIndex = 0;  // 最高峰索引
    uint16_t peakValue = 0;     // 原始峰值
    double resultRaw = 0;       // 未去本底
    double resultBL = 0;        // 去本底
  };

 private:
  // —— 基线估计（给定实现）——
  uint16_t baselineFromFlat(const uint16_t *data, std::size_t size) const;

  // —— 找最高峰索引（给定实现）——
  std::size_t findHighestPeak(std::size_t l, std::size_t r) const;

  // —— 三种峰值算法（核心窗口计算）——
  double peakMethod(PeakType peakType, std::size_t pos, bool rmBL) const;
  double areaMethod(PeakType peakType, std::size_t pos, bool rmBL) const;
  double halfAreaMethod(PeakType peakType, std::size_t pos, bool rmBL) const;
  double convolve(std::size_t center, std::size_t radius, bool rmBL) const;

  // —— 工具 ——
  static std::size_t clamp_index(std::size_t v, std::size_t lo,
                                 std::size_t hi_inclusive) {
    return (v < lo) ? lo : (v > hi_inclusive ? hi_inclusive : v);
  }
  double sampleAt(std::size_t i, bool rmBL) const {
    const double v =
        (i < m_rawSize) ? static_cast<double>(m_rawSignal[i]) : 0.0;
    return rmBL ? (v - static_cast<double>(m_baseline)) : v;
  }
  static std::size_t idxFrom(PeakType t) { return static_cast<std::size_t>(t); }

  // —— 成员 ——
  PeakAlgor m_algo = PeakAlgor::PCM_Peak;

  std::array<Window, kMaxPeaks> m_windows{};
  uint16_t *m_rawSignal = nullptr;
  std::size_t m_rawSize = 0;

  uint16_t m_baseline = 0;
  bool m_lastRemoveBL = false;

  std::array<uint16_t, 2560> m_samples;
};
