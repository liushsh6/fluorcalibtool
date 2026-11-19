#pragma once
#include "PoDef.h"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

constexpr std::size_t kMaxSignalSamples = 2560;
constexpr double kInvalidSignalResult =
    std::numeric_limits<double>::quiet_NaN();
struct PeakInfo {
  PeakType type;
  uint32_t startPos; // Zero-based vendor bounds; endpoints are method-specific.
  uint32_t endPos;
  uint32_t number;
};
// Runtime traces only; these structures are not serialized.
struct PeakCalculation {
  std::vector<double> samples;
  std::vector<std::size_t>
      sampleIndices; // Actual contributors, including repeats.
  double divisor = 1;
};
// Original CalcPeak result geometry. These bounds and coefficients describe
// the vendor's display channel, independently of the calculation contributors
// and the mathematical baseline (notably for methods 10, 11, 12 and 13).
struct PeakGeometry {
  uint16_t from = 0, to = 0;
  float slope = 0, intercept = 0;
  uint32_t valley = 0;
};
struct PeakAnalysis {
  PeakInfo config{};
  std::size_t searchLeft = 0, searchRight = 0;
  int peakIndex = -1;
  uint16_t peakRaw = 0;
  double peakCorrected = 0, baseline = 0;
  double baselineSlope = 0, baselineIntercept = 0;
  double result = kInvalidSignalResult;
  uint32_t resultBits = 0;
  PeakGeometry geometry;
  PeakCalculation trace;
  bool calculated = false, hasBaseline = false;
  std::string error;
};
struct SignalAnalysis {
  std::vector<uint16_t> raw;
  std::vector<PeakAnalysis> peaks;
  uint32_t baseline = 0; // Original scan-level inter-peak baseline.
  PeakAlgor algorithm = PeakAlgor::PCM_HighestPeakArea;
  bool complete = false;
  std::string error;
};
struct FormulaCalculation {
  double result = kInvalidSignalResult;
  std::string error;
};
class SignalAnalyzer {
public:
  void setPeakInfo(const PeakInfo *peaks, std::size_t count);
  bool analyze(const uint16_t *samples, std::size_t count, PeakAlgor algorithm);
  FormulaCalculation evaluateFormula(PeakType p1, PeakType p2, PeakType p3,
                                     FormulaType type) const;
  double peakResultBy(PeakType type) const;
  const SignalAnalysis &analysis() const { return m_analysis; }

private:
  const PeakAnalysis *peakBy(PeakType type) const;
  std::vector<PeakInfo> m_config;
  bool m_validConfig = false;
  SignalAnalysis m_analysis;
};
