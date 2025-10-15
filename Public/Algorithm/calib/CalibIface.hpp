#ifndef CALIBIFACE_H
#define CALIBIFACE_H

#include "Algorithm/Fitting/Interface/FittingEnumDef.h"

namespace calib {

// 定标模型接口
class ICalibModel {
 public:
  virtual ~ICalibModel() {}
  virtual FiitingAlgo algo() const = 0;

  // 1 拟合
  virtual bool fit(const double* x, const double* y, size_t n) = 0;

  // 2 正算 & 3 反算（失败一律返回 NaN）
  virtual double forward(double x) const = 0;
  virtual double inverse(double y) const = 0;

  // 4/5 序列化/反序列化（使用 proto 承载）
  virtual bool serialize(uint8_t* buf, size_t cap, size_t* out_len) const = 0;
  virtual bool deserialize(const uint8_t* buf, size_t len) = 0;

  // 6 可视字符
  virtual bool to_chars(char* out, size_t cap) const = 0;

  // 可选：最少样本
  virtual size_t min_points() const { return 2; }
};

// 具体定标模型抽象
template <size_t StorageBytes, size_t Align = alignof(double)>
struct AnyModel {
  alignas(Align) uint8_t mem[StorageBytes];
  ICalibModel* ptr = nullptr;

  void reset() { ptr = nullptr; }

  template <class T>
  bool emplace() {
    static_assert(sizeof(T) <= StorageBytes, "AnyModel storage too small");
    ptr = new (mem) T();  // placement-new，无堆
    return true;
  }

  // 若需要析构：提供显式 destroy（一般无需 delete）
  void destroy() {
    if (ptr) {
      ptr->~ICalibModel();
      ptr = nullptr;
    }
  }
};

inline double NaN() { return std::numeric_limits<double>::quiet_NaN(); }
}  // namespace calib

#endif  // CALIBIFACE_H
