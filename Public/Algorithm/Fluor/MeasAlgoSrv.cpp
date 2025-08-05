#include "MeasAlgoSrv.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

int MeasAlgoSrv::sm_radius = 3;
std::vector<double> MeasAlgoSrv::sm_kernel = {0.03, 0.1, 0.2, 0.34,
                                              0.2,  0.1, 0.03};

bool MeasAlgoSrv::areaMethod(const std::vector<uint16_t> &data, int num,
                             int &result) {
  int peakPos;
  // if (!findPeakPos(data, peakPos)) {
  //   std::cout << "dont found peak!" << std::endl;
  //   return false;
  // }

  result = 1000;

  return true;
}

bool MeasAlgoSrv::meanMethod(const std::vector<uint16_t> &data, int num,
                             int defau, int &result) {
  int peakPos;
  // if (!findPeakPos(data, peakPos)) {
  //   std::cout << "dont found peak!" << std::endl;
  //   return false;
  // }

  result = 1000;

  return true;
}

uint16_t MeasAlgoSrv::findBaseLine(const std::vector<uint16_t> &signal) {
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

std::pair<std::size_t, uint16_t> MeasAlgoSrv::findPeakPos(
    const std::vector<uint16_t> rawSignal, std::size_t l, std::size_t r) {
  if (rawSignal.empty() || l > r)
    throw std::invalid_argument("Invalid range or empty signal.");

  double maxSmoothed = -std::numeric_limits<double>::infinity();
  std::size_t peakIndex = l;

  // 对区间 [a, b] 逐点做卷积
  for (std::size_t i = l; i <= r; ++i) {
    double acc = 0.0;
    for (std::size_t k = 0; k < sm_kernel.size(); ++k) {
      const int idx = static_cast<int>(i) + static_cast<int>(k) -
                      static_cast<int>(sm_radius);
      if (idx < 0 || idx >= static_cast<int>(rawSignal.size()))
        continue;  // 窗口超界时忽略

      acc += sm_kernel[k] * static_cast<double>(rawSignal[idx]);
    }

    if (acc > maxSmoothed) {
      maxSmoothed = acc;
      peakIndex = i;
    }
  }
  return {peakIndex, rawSignal[peakIndex]};
}
