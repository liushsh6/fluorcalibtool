#pragma once

#include "PoDef.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

constexpr std::size_t kMaxPeaks = 4;
constexpr std::size_t kMaxSignalSamples = 2560;
constexpr double kInvalidSignalResult =
    std::numeric_limits<double>::quiet_NaN();

struct PeakInfo {
  PeakType type;
  uint32_t startPos; // 零基索引，闭区间
  uint32_t endPos;
  uint32_t number;
};

// 运行时计算记录，不参与数据库或协议序列化。
struct PeakCalculation {
  std::size_t left = 0, right = 0;
  std::size_t maximumIndex = 0;
  double maximum = 0;
  double halfThreshold = 0;
  std::size_t segmentLeft = 0, segmentRight = 0;
  bool hasHalfSegment = false;
  double baselineLevel = 0;
  bool executed = false;
  bool usesRawFallback = false; // 原版无可用本底时直接采用原始信号结果
  std::vector<double> samples;  // 实际读取的信号值，与 contributions 同点位
  double sum = 0;
  double divisor = 1;
  double result = kInvalidSignalResult;
  std::vector<double> contributions; // 与 [left,right] 逐点对应，之和为 result
};

struct PeakAnalysis {
  PeakInfo config{};
  std::size_t searchLeft = 0, searchRight = 0;
  std::size_t effectiveWidth = 1;
  std::size_t peakIndex = 0;
  uint16_t peakRaw = 0, peakCorrected = 0, baseline = 0;
  std::vector<std::size_t> sortedIndices; // 按原始强度升序，同高保留点位顺序
  std::size_t candidateBegin = 0, candidateEnd = 0; // 排序名次，左闭右开
  std::size_t medianLow = 0, medianHigh = 0;
  PeakCalculation raw, corrected;
  bool calculated = false;
  std::string error;
};

struct SignalAnalysis {
  std::vector<uint16_t> raw;
  std::vector<PeakAnalysis> peaks;
  std::vector<uint16_t> correctedSignal, appliedBaselines;
  std::vector<int> baselineOwners; // -1 表示未写入去本底缓存的区间外点
  PeakAlgor algorithm = PeakAlgor::PCM_Peak;
  bool removeBaseline = false;
  bool complete = false;
  std::string error;
};

struct FormulaCalculation {
  FormulaType type{};
  std::array<PeakType, 3> peaks{};
  std::array<bool, 3> used{};
  std::array<double, 3> inputs{
      {kInvalidSignalResult, kInvalidSignalResult, kInvalidSignalResult}};
  double numerator = kInvalidSignalResult;
  double denominator = kInvalidSignalResult;
  double intermediate = kInvalidSignalResult;
  double secondDenominator = kInvalidSignalResult;
  double result = kInvalidSignalResult;
  std::string error;
};

class SignalAnalyzer {
public:
  SignalAnalyzer() noexcept;
  void setPeakInfo(const PeakInfo *peaks, std::size_t count);
  bool findPeaksPos(const uint8_t *bytes, std::size_t byteCount);
  bool findPeaksPos(const uint16_t *samples, std::size_t count);
  bool calcPeaksResult(PeakAlgor algorithm, bool removeBaseline);
  FormulaCalculation evaluateFormula(PeakType p1, PeakType p2, PeakType p3,
                                     FormulaType type) const;
  double calcFinalResult(PeakType p1, PeakType p2, PeakType p3,
                         FormulaType type) const;
  double peakIndexBy(PeakType type) const;
  double peakValueBy(PeakType type) const;
  uint16_t peakRawValueBy(PeakType type) const;
  double peakResultBy(PeakType type) const;
  uint16_t baselineValueBy(PeakType type) const;
  const SignalAnalysis &analysis() const { return m_analysis; }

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
  bool loadAndFind(const uint8_t *samples, std::size_t count);
  bool loadAndFind(const uint16_t *samples, std::size_t count);
  bool computeOriginal(PeakAlgor algorithm, bool removeBaseline);
  void capture(bool success, const std::string &error);
  PeakCalculation &calculationFor(const Window &window, bool corrected) const;
  std::vector<PeakInfo> m_config;
  SignalAnalysis m_analysis;
  bool m_found = false, m_calculated = false;
  mutable std::array<PeakCalculation, kMaxPeaks> m_rawCalculations{},
      m_correctedCalculations{};
  std::array<uint16_t, kMaxSignalSamples> m_appliedBaselines{};
  std::array<int, kMaxSignalSamples> m_baselineOwners{};
};
