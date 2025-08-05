#ifndef MEASALGOSRV_H
#define MEASALGOSRV_H

#include <cstdint>
#include <vector>

class MeasAlgoSrv {
 public:
  static bool areaMethod(const std::vector<uint16_t> &data, int num,
                         int &result);
  static bool meanMethod(const std::vector<uint16_t> &data, int num, int defau,
                         int &result);

  static uint16_t findBaseLine(const std::vector<uint16_t> &signal);

 private:
  static std::pair<std::size_t, uint16_t> findPeakPos(
      const std::vector<uint16_t> data, std::size_t l, std::size_t r);

 private:
  static int sm_radius;
  static std::vector<double> sm_kernel;
};

#endif  // MEASALGOSRV_H
