#include "SignalAnalyzer.h"

#include <cmath>
#include <limits>

int SignalAnalyzer::sm_radius = 3;
std::vector<double> SignalAnalyzer::sm_kernel = {0.03, 0.1, 0.2, 0.34,
                                                 0.2,  0.1, 0.03};

SignalAnalyzer::SignalAnalyzer(const std::vector<uint16_t> &signal)
    : m_rawSignal(signal) {}

uint16_t SignalAnalyzer::findBaseLine() {
  m_baseLine = baselineFromFlat(m_rawSignal);
  return m_baseLine;
}

double SignalAnalyzer::areaMethod(peak_t &peak, int num) {
  int left = peak.first - num / 2;
  if (left < 0) left = 0;
  int right = peak.first + num / 2 - 1;
  if (right >= m_rawSignal.size()) right = m_rawSignal.size() - 1;

  double sum = 0;
  for (int i = left; i < right; i++) {
    sum += (m_rawSignal[i] - m_baseLine);
  }

  return sum;
}

double SignalAnalyzer::meanMethod(peak_t &peak, int num) {
  int left = peak.first - num / 2;
  if (left < 0) left = 0;
  int right = peak.first + num / 2 - 1;
  if (right >= m_rawSignal.size()) right = m_rawSignal.size() - 1;

  double sum = 0;
  for (int i = left; i < right; i++) {
    sum += (m_rawSignal[i] - m_baseLine);
  }

  return (sum / num);
}

std::vector<peak_t> SignalAnalyzer::findPeaks(
    const std::vector<range_t> &rangeVect) {
  std::vector<std::pair<std::size_t, uint16_t> > m_peaks;
  for (auto range : rangeVect) {
    m_peaks.push_back(findHighestPeak(range.first, range.second));
  }
  return m_peaks;
}

peak_t SignalAnalyzer::findHighestPeak(std::size_t l, std::size_t r) {
  if (m_rawSignal.empty() || l > r)
    throw std::invalid_argument("Invalid range or empty signal.");

  double maxSmoothed = -std::numeric_limits<double>::infinity();
  std::size_t peakIndex = l;

  // 对区间 [a, b] 逐点做卷积
  for (std::size_t i = l; i <= r; ++i) {
    double acc = 0.0;
    for (std::size_t k = 0; k < sm_kernel.size(); ++k) {
      const int idx = static_cast<int>(i) + static_cast<int>(k) -
                      static_cast<int>(sm_radius);
      if (idx < 0 || idx >= static_cast<int>(m_rawSignal.size()))
        continue;  // 窗口超界时忽略

      acc += sm_kernel[k] * static_cast<double>(m_rawSignal[idx]);
    }

    if (acc > maxSmoothed) {
      maxSmoothed = acc;
      peakIndex = i;
    }
  }
  return {peakIndex, m_rawSignal[peakIndex]};
}

uint16_t SignalAnalyzer::baselineFromFlat(const std::vector<uint16_t> &signal) {
  if (signal.size() < 3)
    throw std::invalid_argument("Signal too short for baseline estimation");

  uint16_t diffThresh = 10;
  double madFactor = 3.5;
  double trimFrac = 0.10;

  /* ---------- 1 提取平整点 ---------- */
  std::vector<uint16_t> flats;
  flats.reserve(signal.size());
  for (std::size_t i = 1; i < signal.size(); ++i) {
    uint16_t dy = static_cast<uint16_t>(std::abs(
        static_cast<int>(signal[i]) - static_cast<int>(signal[i - 1])));
    if (dy <= diffThresh) flats.push_back(signal[i]);
  }

  /* ---------- 2 中位数 ---------- */
  std::nth_element(flats.begin(), flats.begin() + flats.size() / 2,
                   flats.end());
  const uint16_t med = flats[flats.size() / 2];

  /* ---------- 3 MAD 中位数绝对偏差 ---------- */
  std::vector<double> absDev;
  absDev.reserve(flats.size());
  for (uint16_t v : flats) absDev.push_back(std::abs(double(v) - med));
  std::nth_element(absDev.begin(), absDev.begin() + absDev.size() / 2,
                   absDev.end());
  const double MAD = absDev[absDev.size() / 2];
  const double threshold = madFactor * MAD;

  std::vector<uint16_t> inliers;
  inliers.reserve(flats.size());
  for (uint16_t v : flats)
    if (std::abs(double(v) - med) <= threshold) inliers.push_back(v);

  if (inliers.empty())
    throw std::runtime_error("All flat points flagged as outliers");

  /* ---------- 4 截尾均值 ---------- */
  std::sort(inliers.begin(), inliers.end());
  std::size_t cut = static_cast<std::size_t>(trimFrac * inliers.size());
  std::size_t start = std::min(cut, inliers.size() - 1);
  std::size_t end = inliers.size() - start;

  double sum = 0.0;
  for (std::size_t i = start; i < end; ++i) sum += inliers[i];
  double mean = sum / static_cast<double>(end - start);

  return static_cast<uint16_t>(std::round(mean));
}
