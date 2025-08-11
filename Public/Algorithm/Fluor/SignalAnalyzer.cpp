#include "SignalAnalyzer.h"

#include <cmath>
#include <cstdint>

#include "Database/Base/PoDef.h"
#include "Utils/MacrosLog.h"

int SignalAnalyzer::sm_radius = 3;
std::vector<double> SignalAnalyzer::sm_kernel = {0.03, 0.1, 0.2, 0.34,
                                                 0.2,  0.1, 0.03};

using CalcFunc = std::function<double(double, double, double, double)>;
static const std::map<CalculateType, CalcFunc> gc_calcMap = {
    {CalculateType::CT_X1, [](double c, double, double, double) { return c; }},
    {CalculateType::CT_X2,
     [](double, double t1, double, double) { return t1; }},
    {CalculateType::CT_X1_X2,
     [](double c, double t1, double, double) { return c / t1; }},
    {CalculateType::CT_X2_X1,
     [](double c, double t1, double, double) { return t1 / c; }},
    {CalculateType::CT_X3,
     [](double, double, double t2, double) { return t2; }},
    {CalculateType::CT_X1_X3,
     [](double c, double, double t2, double) { return c / t2; }},
    {CalculateType::CT_X2_X3,
     [](double c, double, double t2, double) { return t2 / c; }},
    {CalculateType::CT_X3_X1,
     [](double, double t1, double t2, double) { return t1 / t2; }},
    {CalculateType::CT_X3_X2,
     [](double, double t1, double t2, double) { return t2 / t1; }},
    {CalculateType::CT_X4,
     [](double, double, double, double t3) { return t3; }},
    {CalculateType::CT_X1_X4,
     [](double c, double, double, double t3) { return c / t3; }},
    {CalculateType::CT_X2_X4,
     [](double, double t1, double, double t3) { return t1 / t3; }},
    {CalculateType::CT_X3_X4,
     [](double, double, double t2, double t3) { return t2 / t3; }},
    {CalculateType::CT_X4_X1,
     [](double c, double, double, double t3) { return t3 / c; }},
    {CalculateType::CT_X4_X2,
     [](double, double t1, double, double t3) { return t3 / t1; }},
    {CalculateType::CT_X4_X3,
     [](double, double, double t2, double t3) { return t3 / t2; }},
};

SignalAnalyzer::SignalAnalyzer() {}

void SignalAnalyzer::setPeakVect(PeakPtrVect peakVect) {
  m_peakMap[PeakType::PT_X1].clear();
  m_peakMap[PeakType::PT_X2].clear();
  m_peakMap[PeakType::PT_X3].clear();
  m_peakMap[PeakType::PT_X4].clear();

  for (auto peak : peakVect) {
    m_peakMap[peak->m_peakType] = peak;
  }
}

void SignalAnalyzer::setPeakVect(std::vector<range_t> rVect,
                                 std::vector<int> nVect) {
  // m_peakMap[PeakType::PT_X1].clear();
  // m_peakMap[PeakType::PT_X2].clear();
  // m_peakMap[PeakType::PT_X3].clear();
  // m_peakMap[PeakType::PT_X4].clear();

  for (int i = 0; i < rVect.size(); i++) {
    PeakPtr ptr(new PeakPo);
    ptr->m_startPos = rVect[i].first;
    ptr->m_endPos = rVect[i].second;
    ptr->m_number = nVect[i];
    ptr->m_peakType = (PeakType)i;
    m_peakMap[ptr->m_peakType] = ptr;
  }
}

std::vector<uint16_t> SignalAnalyzer::findPeaks(QByteArray rawData,
                                                bool rmBase) {
  if (rawData.size() < 4 || (rawData.size() & 1)) return {};

  auto sampleCount = rawData.size() / 2 - 2;
  if (sampleCount < 0) return {};

  m_maxSignal = 0;
  m_rawSignal.clear();
  m_rawSignal.resize(sampleCount);
  for (int sigIdx = 0; sigIdx < sampleCount; ++sigIdx) {
    int byteIdx = (sigIdx + 2) * 2;  // real byte offset

    uint16_t yDat = (static_cast<uchar>(rawData[byteIdx]) << 8) |
                    static_cast<uchar>(rawData[byteIdx + 1]);
    m_rawSignal[sigIdx] = yDat;
    m_maxSignal = std::max(m_maxSignal, yDat);
  }

  if (rmBase) {
    m_baseLine = baselineFromFlat(m_rawSignal);
    for (auto &rawSignal : m_rawSignal) {
      rawSignal = (m_baseLine < rawSignal) ? (rawSignal - m_baseLine) : 0;
    }
  }

  m_peaks.clear();
  for (auto peak : m_peakMap.values()) {
    if (peak) {
      // LOG_DEBUG << peak->m_startPos << peak->m_endPos;
      m_peaks.push_back(findHighestPeak(peak->m_startPos, peak->m_endPos));
    }
  }
  return m_peaks;
}

std::vector<double> SignalAnalyzer::calcPeakResult(PeakAlgor algo) {
  auto safeVal = [&](PeakType type, std::size_t idx) -> double {
    if (idx >= m_peaks.size() || !m_peaks[idx]) return 0.0;
    switch (algo) {
      case PeakAlgor::PCM_Peak:
        return peakMethod(type, m_peaks[idx]);
      case PeakAlgor::PCM_Area:
        return areaMethod(type, m_peaks[idx]);
      case PeakAlgor::PCM_HalfArea:
        return halfAreaMethod(type, m_peaks[idx]);
        break;
    }
    return 0.0;
  };

  // —— 依次取 X1~X4
  m_x1 = safeVal(PeakType::PT_X1, 0);
  m_x2 = safeVal(PeakType::PT_X2, 1);
  m_x3 = safeVal(PeakType::PT_X3, 2);
  m_x4 = safeVal(PeakType::PT_X4, 3);

  // auto rst = SignalAnalyzer::calcResult(calcType, x1, x2, x3, x4);

  return {m_x1, m_x2, m_x3, m_x4};
}

double SignalAnalyzer::calcFinalResult(CalculateType calcType) {
  return SignalAnalyzer::calcResult(calcType, m_x1, m_x2, m_x3, m_x4);
}

std::vector<double> SignalAnalyzer::calcFinalResult() {
  std::vector<double> rstArr(16);
  rstArr[0] = m_x1;
  rstArr[1] = m_x2;
  rstArr[2] = m_x1 / m_x2;
  rstArr[3] = m_x2 / m_x1;
  rstArr[4] = m_x3;
  rstArr[5] = m_x1 / m_x3;
  rstArr[6] = m_x3 / m_x1;
  rstArr[7] = m_x2 / m_x3;
  rstArr[8] = m_x3 / m_x2;
  rstArr[9] = m_x4;
  rstArr[10] = m_x1 / m_x4;
  rstArr[11] = m_x2 / m_x4;
  rstArr[12] = m_x3 / m_x4;
  rstArr[13] = m_x4 / m_x1;
  rstArr[14] = m_x4 / m_x2;
  rstArr[15] = m_x4 / m_x3;

  return rstArr;
}

const std::vector<uint16_t> &SignalAnalyzer::rawSignal() const {
  return m_rawSignal;
}

double SignalAnalyzer::peakMethod(PeakType peakType, int pos) {
  if (!m_peakMap.contains(peakType)) return 0;
  auto peak = m_peakMap.value(peakType);
  if (!peak) return 0;

  int left = std::max((quint32)0, pos - peak->m_number / 2);
  int right =
      std::min((quint32)m_rawSignal.size() - 1, pos + peak->m_number / 2 - 1);

  if (left > right) return 0;

  double sum = 0;
  int count = right - left + 1;
  for (int i = left; i <= right; i++) {
    sum += (m_rawSignal[i] /* - m_baseLine */);
  }

  return count > 0 ? (sum / count) : 0;
}

double SignalAnalyzer::areaMethod(PeakType peakType, int pos) {
  if (!m_peakMap.contains(peakType)) return 0;
  auto peak = m_peakMap.value(peakType);
  if (!peak) return 0;

  int left = std::max((quint32)0, pos - peak->m_number / 2);
  int right =
      std::min((quint32)m_rawSignal.size() - 1, pos + peak->m_number / 2 - 1);

  if (left > right) return 0;

  double sum = 0;
  for (int i = left; i <= right; i++) {
    sum += (m_rawSignal[i] /* - m_baseLine */);
  }
  return sum;
}

double SignalAnalyzer::halfAreaMethod(PeakType peakType, int pos) {
  if (!m_peakMap.contains(peakType)) return 0;
  auto peak = m_peakMap.value(peakType);
  if (!peak) return 0;

  int left = std::max((quint32)0, pos - peak->m_number / 2);
  int right =
      std::min((quint32)m_rawSignal.size() - 1, pos + peak->m_number / 2 - 1);

  if (left > right) return 0;

  uint16_t half = std::min(m_rawSignal[left], m_rawSignal[right]) / 2;

  double sum = 0;
  for (int i = left; i <= right; i++) {
    sum += (m_rawSignal[i] - half);
  }
  return sum;
}

double SignalAnalyzer::calcResult(CalculateType ct, double x1, double x2,
                                  double x3, double x4) {
  double rst;
  auto it = gc_calcMap.find(ct);
  if (it != gc_calcMap.end()) {
    rst = it->second(x1, x2, x3, x4);
  } else {
    rst = 0;
  }

  return rst;
}

uint32_t SignalAnalyzer::findHighestPeak(std::size_t l, std::size_t r) {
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
  return peakIndex;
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
