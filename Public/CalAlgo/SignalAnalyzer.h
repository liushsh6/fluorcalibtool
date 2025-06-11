#ifndef SIGNALANALYZER_H
#define SIGNALANALYZER_H

#include <vector>

using peak_t = std::pair<std::size_t, uint16_t>;
using range_t = std::pair<std::size_t, std::size_t>;

class SignalAnalyzer {
 public:
  SignalAnalyzer(const std::vector<uint16_t> &signal);
  uint16_t findBaseLine();

  double areaMethod(peak_t &peak, int num);
  double meanMethod(peak_t &peak, int num);

 public:
  std::vector<peak_t> findPeaks(const std::vector<range_t> &rangeVect);

 private:
  uint16_t baselineFromFlat(const std::vector<uint16_t> &signal);
  peak_t findHighestPeak(std::size_t l, std::size_t r);

 private:
  static int sm_radius;
  static std::vector<double> sm_kernel;

  bool m_isRemoveBase;
  uint16_t m_baseLine = 0;
  std::vector<uint16_t> m_rawSignal;
};

#endif  // SIGNALANALYZER_H
