#include "SignalAnalyzer.h"
#include "PeakAlgorithms.hpp"
#include <array>
#include <cmath>

namespace {
std::string statusText(fluor_peak::Status status) {
  switch (status) {
  case fluor_peak::Ok:
    return {};
  case fluor_peak::UnsupportedAlgorithm:
    return "invalid_algorithm";
  case fluor_peak::InsufficientPoints:
    return "insufficient_points";
  case fluor_peak::NoPeak:
    return "no_peak";
  default:
    return "invalid_signal_configuration";
  }
}
} // namespace

void SignalAnalyzer::setPeakInfo(const PeakInfo *peaks, std::size_t count) {
  m_analysis = {};
  m_config.clear();
  m_validConfig = peaks && count > 0 && count <= kMaxPeaks;
  if (!m_validConfig)
    return;
  std::array<bool, kMaxPeaks> seen{};
  for (std::size_t i = 0; i < count; ++i) {
    const auto &p = peaks[i];
    const auto type = static_cast<std::size_t>(p.type);
    if (type >= seen.size() || seen[type] || p.startPos >= p.endPos ||
        p.endPos > kMaxSignalSamples || !p.number || p.number > 255) {
      m_validConfig = false;
      break;
    }
    seen[type] = true;
    m_config.push_back(p);
  }
}

bool SignalAnalyzer::analyze(const uint16_t *samples, std::size_t count,
                             PeakAlgor algorithm) {
  m_analysis = {};
  m_analysis.algorithm = algorithm;
  if (!validPeakAlgorithm(static_cast<uint32_t>(algorithm))) {
    m_analysis.error = "invalid_algorithm";
    return false;
  }
  if (!samples || !count || count > kMaxSignalSamples || !m_validConfig) {
    m_analysis.error = "invalid_signal_configuration";
    return false;
  }
  m_analysis.raw.assign(samples, samples + count);
  std::vector<uint32_t> raw(samples, samples + count);
  std::vector<fluor_peak::PeakConfig> configs;
  for (const auto &p : m_config) {
    if (p.endPos > count) {
      m_analysis.error = "invalid_search_range";
      return false;
    }
    fluor_peak::PeakConfig config{};
    config.type = uint8_t(p.type);
    config.start = uint16_t(p.startPos);
    config.end = uint16_t(p.endPos);
    config.number = uint8_t(p.number);
    config.algorithm = uint8_t(algorithm);
    configs.push_back(config);
  }
  // Explicit target configuration (reference=0, shared background mode=0).
  // Intrinsic algorithm baselines execute independently of the saved bool.
  const auto result =
      fluor_peak::analyze(raw.data(), raw.size(), configs.data(),
                          configs.size(), fluor_peak::Options{});
  m_analysis.error = statusText(result.status);
  m_analysis.baseline = result.baseline;
  m_analysis.complete =
      result.status == fluor_peak::Ok && result.peaks.size() == m_config.size();
  for (std::size_t i = 0; i < result.peaks.size() && i < m_config.size(); ++i) {
    const auto &r = result.peaks[i];
    PeakAnalysis p;
    p.config = m_config[i];
    p.searchLeft = p.config.startPos;
    p.searchRight = p.config.endPos;
    p.error = statusText(r.status);
    p.calculated = m_analysis.complete && r.status == fluor_peak::Ok;
    p.peakIndex = r.peak_index;
    if (r.peak_index >= 0 && std::size_t(r.peak_index) < count)
      p.peakRaw = samples[std::size_t(p.peakIndex)];
    p.hasBaseline = r.has_baseline;
    p.baselineSlope = r.baseline_slope;
    p.baselineIntercept = r.baseline_intercept;
    p.baseline =
        p.hasBaseline ? p.baselineSlope * p.peakIndex + p.baselineIntercept : 0;
    p.peakCorrected = double(p.peakRaw) - p.baseline;
    p.result = p.calculated ? double(r.value) : kInvalidSignalResult;
    p.resultBits = r.raw_bits;
    p.geometry.from = uint16_t(r.left);
    p.geometry.to = uint16_t(r.right);
    p.geometry.slope = r.vendor_slope;
    p.geometry.intercept = r.vendor_intercept;
    p.geometry.valley = r.vendor_valley;
    p.trace.divisor = r.divisor;
    if (p.calculated) {
      p.trace.sampleIndices = r.sample_indices;
      p.trace.samples = r.samples;
    }
    m_analysis.peaks.push_back(std::move(p));
  }
  return m_analysis.complete;
}

const PeakAnalysis *SignalAnalyzer::peakBy(PeakType type) const {
  for (const auto &peak : m_analysis.peaks)
    if (peak.config.type == type && peak.calculated)
      return &peak;
  return nullptr;
}
double SignalAnalyzer::peakResultBy(PeakType type) const {
  const auto *peak = peakBy(type);
  return peak ? peak->result : kInvalidSignalResult;
}

FormulaCalculation SignalAnalyzer::evaluateFormula(PeakType p1, PeakType p2,
                                                   PeakType p3,
                                                   FormulaType type) const {
  FormulaCalculation f;
  if (!m_analysis.complete) {
    f.error = "not_calculated";
    return f;
  }
  if (type >= FormulaType::Count) {
    f.error = "invalid_formula";
    return f;
  }
  const std::array<PeakType, 3> types{{p1, p2, p3}};
  const std::array<bool, 3> used{
      {true, type != FormulaType::P1Only,
       type == FormulaType::P1PlusP2PlusP3 ||
           type == FormulaType::P1PlusP2OverP3 ||
           type == FormulaType::P1OverP1PlusP2PlusP3 ||
           type == FormulaType::P1OverP2PlusP3 ||
           type == FormulaType::P1OverP2OverP3}};
  std::array<double, 3> values{};
  for (std::size_t i = 0; i < 3; ++i)
    if (used[i]) {
      values[i] = peakResultBy(types[i]);
      if (!std::isfinite(values[i])) {
        f.error = "missing_or_invalid_peak";
        return f;
      }
    }
  const double a = values[0], b = values[1], c = values[2];
  double numerator = a, denominator = 1;
  switch (type) {
  case FormulaType::P1OverP2:
    denominator = b;
    break;
  case FormulaType::P1Only:
    break;
  case FormulaType::P1PlusP2:
    numerator = a + b;
    break;
  case FormulaType::P1PlusP2PlusP3:
    numerator = a + b + c;
    break;
  case FormulaType::P1PlusP2OverP3:
    numerator = a + b;
    denominator = c;
    break;
  case FormulaType::P1OverP1PlusP2PlusP3:
    denominator = a + b + c;
    break;
  case FormulaType::P1OverP1PlusP2:
    denominator = a + b;
    break;
  case FormulaType::P1OverP2PlusP3:
    denominator = b + c;
    break;
  case FormulaType::P1OverP2OverP3:
    if (b == 0 || c == 0) {
      f.error = "zero_denominator";
      return f;
    }
    denominator = c;
    numerator = a / b;
    break;
  default:
    f.error = "invalid_formula";
    return f;
  }
  if (denominator == 0) {
    f.error = "zero_denominator";
    return f;
  }
  f.result = numerator / denominator;
  if (!std::isfinite(f.result)) {
    f.result = kInvalidSignalResult;
    f.error = "invalid_formula_result";
  }
  return f;
}
