// ==== ModelCRTP.hpp ====
#pragma once
#include "CalibIface.hpp"
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace fitting {

namespace detail {

// C++14兼容的SFINAE检测 - 检测是否存在 eval_inverse(double) const
template <class T> class has_eval_inverse {
  template <class U>
  static auto test(int) -> decltype(std::declval<const U>().eval_inverse(0.0),
                                    std::true_type());
  template <class> static auto test(...) -> std::false_type;

public:
  static constexpr bool value =
      std::is_same<decltype(test<T>(0)), std::true_type>::value;
};

// C++14兼容的SFINAE检测 - 检测是否存在 format_params(char*, size_t) const
template <class T> class has_format_params {
  template <class U>
  static auto
  test(int) -> decltype(std::declval<const U>().format_params((char *)nullptr,
                                                              std::size_t{}),
                        std::true_type());
  template <class> static auto test(...) -> std::false_type;

public:
  static constexpr bool value =
      std::is_same<decltype(test<T>(0)), std::true_type>::value;
};

inline bool append_format(char *&out, std::size_t &remain, const char *fmt,
                          ...) {
  if (!out || !remain)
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


template <class Derived, calib::FiitingAlgo AlgoTag, class PbAdapter>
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
        y,
        std::integral_constant<bool, detail::has_eval_inverse<Self>::value>());
  }

  bool serialize(uint8_t *buf, size_t cap, size_t *out_len) const override {
    return PbAdapter::serialize(params_, buf, cap, out_len);
  }

  bool deserialize(const uint8_t *buf, size_t len) override {
    Pb tmp;
    if (!PbAdapter::parse(tmp, buf, len))
      return false;
    params_ = tmp;
    return true;
  }

  bool to_chars(char *out, size_t cap) const override {
    return to_chars_impl(
        out, cap,
        std::integral_constant<bool, detail::has_format_params<Self>::value>());
  }

  size_t min_points() const override { return 2; }

  void set_linear_domain(double low, double high) {
    m_lowLin = low;
    m_highLin = high;
  }

  double domain_low() const { return m_lowLin; }
  double domain_high() const { return m_highLin; }

protected:
  Pb &params() { return params_; }
  const Pb &params() const { return params_; }

private:
  double inverse_impl(double y, std::true_type) const {
    return static_cast<const Self *>(this)->eval_inverse(y);
  }
  
  double inverse_impl(double y, std::false_type) const {
    return bisection_inverse(y);
  }

  bool to_chars_impl(char *out, size_t cap, std::true_type) const {
    return static_cast<const Self *>(this)->format_params(out, cap);
  }

  bool to_chars_impl(char *out, size_t cap, std::false_type) const {
    int n = std::snprintf(out, cap, "algo=%d, domain=[%.6g,%.6g]", int(AlgoTag),
                          m_lowLin, m_highLin);
    return (n > 0 && size_t(n) < cap);
  }

  double bisection_inverse(double y) const {
    if (!std::isfinite(m_lowLin) || !std::isfinite(m_highLin) ||
        m_lowLin >= m_highLin) {
      return std::numeric_limits<double>::quiet_NaN();
    }

    const int max_iterations = Limits::inverse_iterations;
    const double tolerance = 1e-10;

    double x_low = m_lowLin;
    double x_high = m_highLin;

    for (int i = 0; i < max_iterations; ++i) {
      double x_mid = (x_low + x_high) * 0.5;
      double y_mid = static_cast<const Self *>(this)->eval_forward(x_mid);

      if (!std::isfinite(y_mid)) {
        return std::numeric_limits<double>::quiet_NaN();
      }

      double diff = y_mid - y;
      if (std::abs(diff) < tolerance) {
        return x_mid;
      }

      if (diff > 0) {
        x_high = x_mid;
      } else {
        x_low = x_mid;
      }

      if (std::abs(x_high - x_low) < tolerance) {
        return x_mid;
      }
    }

    return std::numeric_limits<double>::quiet_NaN();
  }

private:
  double m_lowLin = 0.0;
  double m_highLin = 1.0;
  Pb params_{};
};

} // namespace fitting