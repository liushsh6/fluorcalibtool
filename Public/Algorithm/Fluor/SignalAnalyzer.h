#ifndef SIGNALANALYZER_H
#define SIGNALANALYZER_H

#include <vector>

#include "Database/Po/PeakPo.h"
#include "Database/Po/SubItemPo.h"

using peak_t = std::pair<std::size_t, uint16_t>;
using range_t = std::pair<std::size_t, std::size_t>;

class SignalAnalyzer {
 public:
  SignalAnalyzer();
  void setPeakVect(PeakPtrVect peakVect);
  void setPeakVect(std::vector<range_t> rVect, std::vector<int> nVect);
  std::vector<uint16_t> findPeaks(QByteArray rawData, bool rmBase = false);

  std::vector<double> calcPeakResult(PeakAlgor algo);
  double calcFinalResult(CalculateType calcType);
  std::vector<double> calcFinalResult();

  const std::vector<uint16_t> &rawSignal() const;
  uint16_t maxSignal() const { return m_maxSignal; }

 private:
  double peakMethod(PeakType peakType, int pos);
  double areaMethod(PeakType peakType, int pos);
  double halfAreaMethod(PeakType peakType, int pos);

  static double calcResult(CalculateType ct, double x1, double x2, double x3,
                           double x4);

 private:
  uint16_t baselineFromFlat(const std::vector<uint16_t> &signal);
  uint32_t findHighestPeak(std::size_t l, std::size_t r);

 private:
  double m_baseLine;
  QMap<PeakType, PeakPtr> m_peakMap;

  uint16_t m_maxSignal = 0;
  std::vector<uint16_t> m_peaks;
  std::vector<uint16_t> m_rawSignal;

  double m_x1, m_x2, m_x3, m_x4;

 private:
  static int sm_radius;
  static std::vector<double> sm_kernel;
};

#endif  // SIGNALANALYZER_H
