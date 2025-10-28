#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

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

  struct SampleView {
    const uint16_t *data = nullptr;
    std::size_t size = 0;
  };

  struct ResultView {
    const double *data = nullptr;
    std::size_t size = 0;
  };

public:
  SignalAnalyzer();

  void setPeakWindows(const PeakWindowArray &windows);
  void clearPeakWindows();

  SampleView findPeaks(const uint16_t *samples, std::size_t count,
                       bool removeBaseline = false);
  SampleView findPeaksBytes(const uint8_t *rawBytes, std::size_t byteCount,
                            bool removeBaseline = false);

  ResultView calcPeakResult(PeakAlgor algo);
  double calcFinalResult(CalculateType calcType);
  ResultView calcFinalResultAll();

  SampleView rawSignalView() const {
    return SampleView{m_rawSignal.data(), m_rawSize};
  }

  SampleView peaksView() const {
    return SampleView{m_peaks.data(), m_peakCount};
  }

  uint16_t maxSignal() const { return m_maxSignal; }

private:
  double peakMethod(PeakType peakType, std::size_t pos) const;
  double areaMethod(PeakType peakType, std::size_t pos) const;
  double halfAreaMethod(PeakType peakType, std::size_t pos) const;
  static double calcResult(CalculateType ct, double x1, double x2, double x3,
                           double x4);

  uint16_t baselineFromFlat(const uint16_t *data, std::size_t size) const;
  std::size_t findHighestPeak(std::size_t l, std::size_t r) const;
  double convolve(std::size_t center, std::size_t radius) const;

private:
  static constexpr std::size_t kMaxSamples = 4096;
  PeakWindowArray m_windows{};
  double m_baseLine = 0.0;
  uint16_t m_maxSignal = 0;
  std::array<uint16_t, kMaxSamples> m_rawSignal{};
  std::size_t m_rawSize = 0;
  std::array<uint16_t, 4> m_peaks{};
  std::size_t m_peakCount = 0;

  double m_x1 = 0.0;
  double m_x2 = 0.0;
  double m_x3 = 0.0;
  double m_x4 = 0.0;

  std::array<double, 4> m_peakValues{};
  std::array<double, 16> m_finalValues{};

  static constexpr std::size_t m_peakValueCount = 4;
  static constexpr std::size_t m_finalValueCount = 16;

private:
  static int sm_radius;
  static std::array<double, 7> sm_kernel;
};
