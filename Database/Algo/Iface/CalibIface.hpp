#ifndef CALIBIFACE_H
#define CALIBIFACE_H

#include "FittingEnumDef.hpp"
#include "fitting.pb.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

#include "../Alg/Scale.h"

namespace fitting {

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
  virtual calib::FiitingAlgo algo() const = 0;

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

  // 可选：最少样本
  virtual size_t min_points() const { return 2; }

  void set_domain(double low, double high) {
    if (low >= high)
      return;
    m_lowLin = low;
    m_highLin = high;
  }
  double domain_low() const { return m_lowLin; }
  double domain_high() const { return m_highLin; }

protected:
  // 线性范围
  double m_lowLin = 0.0;
  double m_highLin = 1e6;
};

} // namespace fitting

#endif // CALIBIFACE_H
