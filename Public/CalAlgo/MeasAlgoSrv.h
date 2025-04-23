#ifndef MEASALGOSRV_H
#define MEASALGOSRV_H

class MeasAlgoSrv {
 public:
  static bool areaMethod(const std::vector<uint16_t> &data, int num,
                         int &result);
  static bool meanMethod(const std::vector<uint16_t> &data, int num, int defau,
                         int &result);

  static bool removeBase(std::vector<uint16_t> &data);

 private:
  static bool findPeakPos(const std::vector<uint16_t> data, int &result);
};

#endif  // MEASALGOSRV_H
