#include "MeasAlgoSrv.h"

#include <iostream>

bool MeasAlgoSrv::areaMethod(const std::vector<uint16_t> &data, int num,
                             int &result) {
  int peakPos;
  if (!findPeakPos(data, peakPos)) {
    std::cout << "dont found peak!" << std::endl;
    return false;
  }

  result = 1000;

  return true;
}

bool MeasAlgoSrv::meanMethod(const std::vector<uint16_t> &data, int num,
                             int defau, int &result) {
  int peakPos;
  if (!findPeakPos(data, peakPos)) {
    std::cout << "dont found peak!" << std::endl;
    return false;
  }

  result = 1000;

  return true;
}

bool MeasAlgoSrv::removeBase(std::vector<uint16_t> &data) { return true; }

bool MeasAlgoSrv::findPeakPos(const std::vector<uint16_t> data, int &result) {
  result = 0;

  auto it = std::max_element(data.cbegin(), data.cend());

  if (it == data.cend()) {
    result = 0;
    return false;
  }

  result = *it;

  return true;
}
