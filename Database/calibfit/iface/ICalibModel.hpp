#ifndef CALIBIFACE_H
#define CALIBIFACE_H

#include "FittingEnumDef.hpp"
#include "ModelConcepts.hpp"
#include "fitting.pb.h"

#include "../legacy/Scale.h"

#include <algorithm>
#include <vector>

namespace calibfit {

struct Limits {
  static constexpr std::size_t max_points = 16;
  static constexpr std::size_t max_poly_degree = 6;        // degree ≤ 6
  static constexpr std::size_t max_multiline_segments = 8; // piecewise segments
  static constexpr std::size_t max_spline_segments = 8;    // cubic spline spans
  static constexpr std::size_t max_proto_bytes = 512;      // raw proto buffer
  static constexpr int inverse_iterations = 60;            // bisection steps
};

// 定标模型接口
class ICalibModel {
public:
  virtual ~ICalibModel() {}
  virtual calibfit::FittingAlgo algo() const = 0;

  // 1 拟合
  virtual bool fit(const double *x, const double *y, size_t n) = 0;

  // 2 正算 & 3 反算（失败一律返回 NaN）
  virtual double forward(double x) const = 0;
  virtual double inverse(double y) const = 0;

  // 4/5 序列化/反序列化（使用 proto 承载）
  virtual bool serialize(uint8_t *buf, size_t cap, size_t *out_len) const = 0;
  virtual bool deserialize(const uint8_t *buf, size_t len) = 0;

  // 6 可视字符
  virtual bool to_chars(char *out, size_t cap) const = 0;

  // 7 最少样本点数
  virtual size_t min_points() const { return 2; }
  virtual size_t max_points() const { return Limits::max_points; }

  // 8 线性范围（域）
  virtual void set_linear_domain(double lo, double hi) = 0;
  virtual double domain_low() const = 0;
  virtual double domain_high() const = 0;

  // 9 模型评估指标
  virtual bool calculateDeviationR(const double *x, const double *y, size_t n,
                                   double &outR) const {
    (void)x;
    (void)y;
    (void)n;
    (void)outR;
    return false;
  }

  bool calculateDeviationR(const std::vector<double> &x,
                           const std::vector<double> &y,
                           double &outR) const {
    const size_t n = std::min(x.size(), y.size());
    if (n < 2)
      return false;
    return calculateDeviationR(x.data(), y.data(), n, outR);
  }
};

} // namespace calibfit

#endif // CALIBIFACE_H
