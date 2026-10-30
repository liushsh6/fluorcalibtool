#ifndef CALIBIFACE_H
#define CALIBIFACE_H

#include "FittingEnumDef.hpp"
#include <cstddef>
#include <cstdint>

namespace calibfit {

struct Limits {
  static constexpr std::size_t max_points = 16;
  static constexpr std::size_t max_poly_degree = 6;        // degree ≤ 6
  static constexpr std::size_t max_multiline_segments = 12; // piecewise segments
  static constexpr std::size_t max_spline_segments = 15;    // n <= 16 => at most 15 automatic spans
  static constexpr std::size_t max_proto_bytes = 512;      // raw proto buffer
  static constexpr int inverse_iterations = 60;            // bisection steps
};

// 定标模型接口
class ICalibModel {
public:
  virtual ~ICalibModel() {}
  virtual calibfit::FittingAlgo algo() const = 0;
  // A model has usable coefficients only after a successful fit or decode.
  virtual bool ready() const = 0;

  // 1 拟合
  virtual bool fit(const double *x, const double *y, std::size_t n) = 0;

  // Optional interior knots for continuous segmented regression; other models reject them.
  virtual bool configure_breakpoints(const double *knots, std::size_t n) {
    (void)knots;
    return n == 0;
  }

  // Optional polynomial order. Piecewise polynomial supports 2..5;
  // other fitting models accept the default order used by PcModelAdapter.
  virtual bool configure_polynomial_degree(unsigned degree) {
    return degree == 2;
  }

  // 2 正算 & 3 反算（失败一律返回 NaN）
  virtual double forward(double x) const = 0;
  // 反算得到有限浓度后，统一截断到有效线性范围 [domain_low(), domain_high()]。
  virtual double inverse(double y) const = 0;

  // 4/5 序列化/反序列化（使用 proto 承载）
  virtual bool serialize(uint8_t *buf, std::size_t cap, std::size_t *out_len) const = 0;
  virtual bool deserialize(const uint8_t *buf, std::size_t len) = 0;

  // 6 可视字符
  virtual bool to_chars(char *out, std::size_t cap) const = 0;

  // 7 最少样本点数
  virtual std::size_t min_points() const { return 2; }
  virtual std::size_t max_points() const { return Limits::max_points; }

  // 8 线性范围（域）
  virtual void set_linear_domain(double lo, double hi) = 0;
  virtual double domain_low() const = 0;
  virtual double domain_high() const = 0;

  // 9 模型评估指标
  virtual bool calculateDeviationR(const double *x, const double *y, std::size_t n,
                                   double &outR) const = 0;
};

} // namespace calibfit

#endif // CALIBIFACE_H
