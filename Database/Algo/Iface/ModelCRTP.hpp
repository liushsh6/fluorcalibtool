// ==== ModelCRTP.hpp ====
#pragma once
#include "CalibIface.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <limits>

namespace fitting {

// --- 保底反算策略：二分法（前提：在 [low,high] 单调且有根） ---
struct BisectionInverse {
  template <class Derived>
  static double solve(const Derived &d, double y, double low, double high,
                      int iters = Limits::inverse_iterations) {
    auto f = [&](double x) { return d.eval_forward(x) - y; };
    double a = low, b = high, fa = f(a), fb = f(b);
    if (!(std::isfinite(fa) && std::isfinite(fb)))
      return std::numeric_limits<double>::quiet_NaN();
    if (fa == 0)
      return a;
    if (fb == 0)
      return b;
    // 尝试扩区间（避免同号）
    for (int k = 0; k < 4 && fa * fb > 0; ++k) {
      double len = b - a;
      a -= 0.5 * len;
      b += 0.5 * len;
      fa = f(a);
      fb = f(b);
    }
    if (fa * fb > 0)
      return std::numeric_limits<double>::quiet_NaN();
    for (int i = 0; i < iters; ++i) {
      double c = 0.5 * (a + b), fc = f(c);
      if (std::fabs(fc) <= 1e-12 * (1.0 + std::fabs(y)))
        return c;
      if (fa * fc <= 0) {
        b = c;
        fb = fc;
      } else {
        a = c;
        fa = fc;
      }
    }
    return 0.5 * (a + b);
  }
};

namespace detail {

// --- SFINAE：检测是否存在 eval_inverse(double) const ---
template <class T> class has_eval_inverse {
  template <class U>
  static auto test(int) -> decltype(std::declval<const U>().eval_inverse(0.0),
                                    std::true_type());
  template <class> static auto test(...) -> std::false_type;

public:
  static constexpr bool value =
      std::is_same<decltype(test<T>(0)), std::true_type>::value;
};

template <class T> class has_format_params {
  template <class U>
  static auto test(int)
      -> decltype(std::declval<const U>().format_params((char *)nullptr,
                                                        std::size_t{}),
                  std::true_type());
  template <class> static auto test(...) -> std::false_type;

public:
  static constexpr bool value =
      std::is_same<decltype(test<T>(0)), std::true_type>::value;
};

inline bool append_format(char *&out, std::size_t &remain, const char *fmt, ...) {
  if (!out || remain == 0)
    return false;
  va_list args;
  va_start(args, fmt);
  int n = std::vsnprintf(out, remain, fmt, args);
  va_end(args);
  if (n < 0 || static_cast<std::size_t>(n) >= remain)
    return false;
  out += static_cast<std::size_t>(n);
  remain -= static_cast<std::size_t>(n);
  return true;
}

} // namespace detail

// --- Proto 适配器概念：参见后面的 LinearPbAdapter ---
// 需定义：using Pb; static size_t byte_size(const Pb&);
//        static bool serialize(const Pb&, uint8_t*, size_t, size_t*);
//        static bool parse(Pb&, const uint8_t*, size_t);

template <class Derived, calib::FiitingAlgo AlgoTag, class PbAdapter,
          class InversePolicy = BisectionInverse>
class ModelCRTP : public ICalibModel {
public:
  using Self = Derived;
  using Pb = typename PbAdapter::Pb;

  calib::FiitingAlgo algo() const override { return AlgoTag; }

  bool fit(const double *x, const double *y, size_t n) override {
    if (!x || !y)
      return false;
    if (n < static_cast<const Self *>(this)->min_points())
      return false;
    if (n > Limits::max_points)
      return false;
    return static_cast<Self *>(this)->do_fit(x, y, n);
  }

  double forward(double x) const override {
    return static_cast<const Self *>(this)->eval_forward(x);
  }

  double inverse(double y) const override {
    return inverse_impl(
        y, std::integral_constant<bool, detail::has_eval_inverse<Self>::value>());
  }

  bool serialize(uint8_t *buf, size_t cap, size_t *out_len) const override {
    return PbAdapter::serialize(params_, buf, cap, out_len);
  }
  bool deserialize(const uint8_t *buf, size_t len) override {
    Pb tmp;
    if (!PbAdapter::parse(tmp, buf, len))
      return false;
    params_ = tmp; // 不改算法数据结构
    return true;
  }

  bool to_chars(char *out, size_t cap) const override {
    if constexpr (detail::has_format_params<Self>::value) {
      return static_cast<const Self *>(this)->format_params(out, cap);
    } else {
      int n = std::snprintf(out, cap, "algo=%d, domain=[%.6g,%.6g]",
                            int(AlgoTag), m_lowLin, m_highLin);
      return (n > 0 && size_t(n) < cap);
    }
  }

  size_t min_points() const override { return 2; }

  void set_linear_domain(double low, double high) {
    m_lowLin = low;
    m_highLin = high;
  }
  double domain_low() const { return m_lowLin; }
  double domain_high() const { return m_highLin; }

protected:
  // 给派生类访问存的 Params（就是你 proto 里的 fluor::ParamsXxx）
  Pb &params() { return params_; }
  const Pb &params() const { return params_; }

private:
  // 有 eval_inverse：走解析反算
  double inverse_impl(double y, std::true_type) const {
    return static_cast<const Self *>(this)->eval_inverse(y);
  }
  // 没有 eval_inverse：走通用二分
  double inverse_impl(double y, std::false_type) const {
    return InversePolicy::solve(*static_cast<const Self *>(this), y, m_lowLin,
                                m_highLin);
  }

private:
  double m_lowLin = 0.0;
  double m_highLin = 1.0;
  Pb params_{}; // 不改变你现有的参数类型
};

} // namespace fitting
