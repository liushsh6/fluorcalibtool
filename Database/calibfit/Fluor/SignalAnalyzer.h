#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "PoDef.h"
#include "item.pb.h"

// 最大峰个数（X1~X4）
const std::size_t kMaxPeaks = 4;
// 用于基线估计时可采集的“平坦段”最大数量
const std::size_t kMaxFlatSamples = 600;
// 支持的最大采样点数（与硬件协议对齐）
const std::size_t kMaxSignalSamples = 2560;

struct PeakInfo {
  PeakType type;     // X1~X4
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
  // 1) 根据区间找“最高峰”索引（基于原始信号，不去本底）
  bool findPeaksPos(const uint8_t *samplesRaw, std::size_t count);
  bool findPeaksPos(const uint16_t *samples, std::size_t count);

  // === 计算峰结果 ===
  // 1) 基线 B：若 removeBaseline = true 则用平坦段估计 B，否则 B = 0
  // 2) 在各个峰窗口附近应用指定算法，计算 Raw / 去本底 两套结果
  bool calcPeaksResult(PeakAlgor algo, bool removeBaseline);

  // === 公式计算：Pn <- 指定的三个峰（X1~X4 任意映射） ===
  double calcFinalResult(PeakType p1, PeakType p2, PeakType p3,
                         FormulaType formulaType) const;

  // === 查询单峰信息（已在 findPeaksPos + calcPeaksResult 之后）===
  // 索引与峰值受“去本底”影响（即取决于最近一次 calcPeaksResult 的
  // removeBaseline）
  double peakIndexBy(PeakType x) const; // 返回采样点索引
  double peakValueBy(PeakType x) const; // 返回当前模式下的峰值（去本底或 Raw）
  double peakResultBy(PeakType x) const; // 返回当前的峰结果

  // 原始信号（受“去本底”影响）：
  //  - 最近一次 calcPeaksResult(removeBaseline = false)：返回 Raw 信号
  //  - 最近一次 calcPeaksResult(removeBaseline = true)：返回去本底后的信号
  void signalData(uint16_t *&signal, std::size_t &size);

  // 峰个数 & 本底值（最近一次 calcPeaksResult 的 B）
  std::size_t peakNumber() const;
  uint16_t baselineValue() const;

private:
  struct Window {
    bool valid = false;
    PeakType type{};
    std::size_t start = 0; // 搜索区间 [start, end]
    std::size_t end = 0;
    std::size_t width = 1; // 算法窗口宽度（取值数量，>=1）

    // findPeaksPos 阶段得到的峰位置 & Raw 峰值
    std::size_t peakIndex = 0;
    uint16_t peakValueRaw = 0;

    // 去本底之后的峰值（同一索引）
    uint16_t peakValueBL = 0;

    // 算法计算结果（Raw / 去本底）
    double resultRaw = 0.0;
    double resultBL = 0.0;
  };

  // === 内部工具函数 ===
  static std::size_t idxFrom(PeakType t);
  Window *windowBy(PeakType t);
  const Window *windowBy(PeakType t) const;

  template <typename T> bool loadSamples(const T *src, std::size_t count);

  void resetSignal();
  void resetWindowsRuntime();

  // 统一的“在 m_rawBuffer 上找所有窗口的峰”的实现
  bool findPeaksOnRawBuffer();

  // 基线估计 & 采样访问
  static uint16_t baselineFromFlat(const uint16_t *data, std::size_t count);
  double sampleAt(std::size_t index, bool removeBaseline) const;

  // 各种峰值算法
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
  bool m_lastRemoveBL = false;
};
