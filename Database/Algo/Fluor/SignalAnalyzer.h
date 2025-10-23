#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "Database/Base/PoDef.h"

class SignalAnalyzer {
public:
  struct PeakWindow {
    bool active = false;
    uint32_t start = 0;
    uint32_t end = 0;
    uint32_t width = 0;
  };

  using PeakWindowArray = std::array<PeakWindow, 4>;

public:
  SignalAnalyzer();

  void setPeakWindows(const PeakWindowArray &windows);
  void clearPeakWindows();

  std::vector<uint16_t> findPeaks(const uint16_t *samples, std::size_t count,
                                  bool removeBaseline = false);
  std::vector<uint16_t> findPeaks(const std::vector<uint16_t> &samples,
                                  bool removeBaseline = false);
  std::vector<uint16_t> findPeaksBytes(const uint8_t *rawBytes,
                                       std::size_t byteCount,
                                       bool removeBaseline = false);

  std::vector<double> calcPeakResult(PeakAlgor algo);
  double calcFinalResult(CalculateType calcType);
  std::vector<double> calcFinalResultAll();

  const std::vector<uint16_t> &rawSignal() const { return m_rawSignal; }
  uint16_t maxSignal() const { return m_maxSignal; }

private:
  double peakMethod(PeakType peakType, std::size_t pos) const;
  double areaMethod(PeakType peakType, std::size_t pos) const;
  double halfAreaMethod(PeakType peakType, std::size_t pos) const;
  static double calcResult(CalculateType ct, double x1, double x2, double x3,
                           double x4);

  uint16_t baselineFromFlat(const std::vector<uint16_t> &signal) const;
  std::size_t findHighestPeak(std::size_t l, std::size_t r) const;
  double convolve(std::size_t center, std::size_t radius) const;

private:
  PeakWindowArray m_windows{};
  double m_baseLine = 0.0;
  uint16_t m_maxSignal = 0;
  std::vector<uint16_t> m_peaks;
  std::vector<uint16_t> m_rawSignal;

  double m_x1 = 0.0;
  double m_x2 = 0.0;
  double m_x3 = 0.0;
  double m_x4 = 0.0;

private:
  static int sm_radius;
  static std::array<double, 7> sm_kernel;
};
