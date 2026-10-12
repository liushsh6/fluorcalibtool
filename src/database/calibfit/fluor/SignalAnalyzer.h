#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "PoDef.h"

// 最大峰个数（C/T1/T2/T3）
const std::size_t kMaxPeaks = 4;
// 用于基线估计时可采集的“平坦段”最大数量
const std::size_t kMaxFlatSamples = 600;
// 支持的最大采样点数（与硬件协议对齐）
const std::size_t kMaxSignalSamples = 2560;

struct PeakInfo {
  PeakType type;     // C/T1/T2/T3
  uint32_t startPos; // 起始位（含）
  uint32_t endPos;   // 结束位（含）
  uint32_t number;   // 窗口宽度/取值数量（>=1，建议奇数）
};

class SignalAnalyzer {
public:
  SignalAnalyzer() noexcept;

  // === 配置峰信息 ===
  void setPeakInfo(const PeakInfo *peaks, std::size_t peak_count);

  // === 找峰Pos位置 ===
  bool findPeaksPos(const uint8_t *samplesRaw, std::size_t byteCount);
  bool findPeaksPos(const uint16_t *samples, std::size_t count);

  // === 计算峰结果 ===
  bool calcPeaksResult(PeakAlgor algo, bool removeBaseline);

  // === 公式计算：Pn <- 指定的三个峰（C/T1/T2/T3 任意映射） ===
  double calcFinalResult(PeakType p1, PeakType p2, PeakType p3,
                         FormulaType formulaType) const;

  // === 查询单峰信息 ===
  double peakIndexBy(PeakType x) const; // 采样点索引
  double peakValueBy(PeakType x) const; // 当前模式下峰值（去本底或 Raw）
  uint16_t peakRawValueBy(PeakType x) const; // 原始曲线峰顶 Y 值
  double peakResultBy(PeakType x) const;      // 当前模式下峰结果
  uint16_t baselineValueBy(PeakType x) const; // 窗口本底值

  // === 信号数据 ===
  // 最近一次 calcPeaksResult(removeBaseline = false)：返回 Raw 信号
  // 最近一次 calcPeaksResult(removeBaseline = true)：返回去本底信号
  void signalData(uint16_t *&signal, std::size_t &size);

  // 始终返回未去本底的原始信号
  void rawSignalData(const uint16_t *&signal, std::size_t &size) const;

  // 峰个数 & 基线值（最近一次 calcPeaksResult 的 B）
  std::size_t peakNumber() const;
  uint16_t baselineValue() const;

private:
  struct Window {
    bool valid = false;
    PeakType type{};
    std::size_t start = 0; // 搜索区间 [start, end]
    std::size_t end = 0;
    std::size_t width = 1; // 算法窗口宽度（取值数量，>=1，建议奇数）

    // findPeaksPos 阶段得到的峰位置 & Raw 峰值
    std::size_t peakIndex = 0;
    uint16_t peakValueRaw = 0;

    // 去本底之后的峰值（同一索引）
    uint16_t peakValueBL = 0;

    // 算法计算结果（Raw / 去本底）
    double resultRaw = 0.0;
    double resultBL = 0.0;

    // 每个区间自己的本底（Raw 基础上估计）
    uint16_t baseline = 0;
    bool hasBaseline = false;
  };

  // === 内部工具函数 ===
  static std::size_t idxFrom(PeakType t);
  Window *windowBy(PeakType t);
  const Window *windowBy(PeakType t) const;

  template <typename T> bool loadSamples(const T *src, std::size_t count);

  void resetSignal();
  void resetWindowsRuntime();

  // 基线估计 & 采样访问
  static uint16_t baselineFromFlat(const uint16_t *data, std::size_t count);

  double sampleAt(std::size_t index, bool removeBaseline) const;

  double peakMethod(const Window &w, bool removeBaseline) const;
  double areaMethod(const Window &w, bool removeBaseline) const;
  double halfAreaMethod(const Window &w, bool removeBaseline) const;
  double convolve(std::size_t center, std::size_t radius,
                  bool removeBaseline) const;

private:
  PeakAlgor m_algo;

  std::array<Window, kMaxPeaks> m_windows{};
  std::size_t m_peakCount = 0;

  // 原始 & 去本底信号
  std::array<uint16_t, kMaxSignalSamples> m_rawBuffer{};
  std::array<uint16_t, kMaxSignalSamples> m_blBuffer{};

  std::size_t m_rawSize = 0;
  uint16_t m_baseline = 0;
  bool m_hasBaseline = false;
};
