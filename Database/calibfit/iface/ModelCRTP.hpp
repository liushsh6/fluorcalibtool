// ==== ModelCRTP.hpp ====
#pragma once
#include "ICalibModel.hpp"
#include "ModelConcepts.hpp"

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace calibfit {

struct ModelMetrics {
  double r2 = std::numeric_limits<double>::quiet_NaN();   // 决定系数
  double rmse = std::numeric_limits<double>::quiet_NaN(); // 均方根误差
  double mae = std::numeric_limits<double>::quiet_NaN();  // 平均绝对误差
  double sse = 0.0; // 残差平方和 Σ(yi - ŷi)^2
  double sst = 0.0; // 总变差   Σ(yi - ȳ)^2
  size_t n = 0;     // 参与评估的有效点数
  double r2_adj = std::numeric_limits<double>::quiet_NaN(); // 修正R²（可选）
};

template <class Derived, calibfit::FittingAlgo AlgoTag, class PbAdapter>
class ModelCRTP : public ICalibModel {
public:
  using Self = Derived;
  using Pb = typename PbAdapter::Pb;

  calibfit::FittingAlgo algo() const override { return AlgoTag; }

  bool fit(const double *x, const double *y, size_t n) override {
    if (!x || !y)
      return false;
    const auto *self = static_cast<const Self *>(this);
    const size_t minPts = self->min_points();
    const size_t maxPts = self->max_points();
    if (n < minPts || n > maxPts)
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

  // 评估拟合质量（通用，基于 forward()）
  ModelMetrics evaluate_fit_quality(const double *x, const double *y, size_t n,
                                    bool clamp_to_domain = true,
                                    int param_count_for_adjR2 = 0) const {
    ModelMetrics fm;
    if (!x || !y || n < 2)
      return fm;

    // 1) y 的均值
    double sum_y = 0.0;
    for (size_t i = 0; i < n; ++i)
      sum_y += y[i];
    const double mean_y = sum_y / static_cast<double>(n);

    // 2) 累积误差
    double sse = 0.0, sst = 0.0, mae = 0.0;
    size_t cnt = 0;

    const double lo = domain_low();
    const double hi = domain_high();

    for (size_t i = 0; i < n; ++i) {
      double xi = x[i];
      if (clamp_to_domain && std::isfinite(lo) && std::isfinite(hi) &&
          lo < hi) {
        if (xi < lo)
          xi = lo;
        else if (xi > hi)
          xi = hi;
      }

      const double fi = static_cast<const Self *>(this)->eval_forward(xi);
      if (!std::isfinite(fi))
        continue; // 跳过不可用预测

      const double ri = y[i] - fi;
      sse += ri * ri;
      mae += std::fabs(ri);

      const double dy = y[i] - mean_y;
      sst += dy * dy;

      ++cnt;
    }

    fm.n = cnt;
    fm.sse = sse;
    fm.sst = sst;

    if (cnt >= 2 && sst > 0.0) {
      fm.r2 = 1.0 - (sse / sst);
      fm.rmse = std::sqrt(sse / static_cast<double>(cnt));
      fm.mae = mae / static_cast<double>(cnt);

      // 修正 R²（可选）：p=参数个数（如 3参模型=3）
      if (param_count_for_adjR2 > 0 &&
          static_cast<long>(cnt) - param_count_for_adjR2 - 1 > 0) {
        const double dof_model = static_cast<double>(param_count_for_adjR2);
        const double dof_tot = static_cast<double>(cnt - 1);
        const double dof_err = static_cast<double>(cnt - param_count_for_adjR2);
        // R²_adj = 1 - (SSE/(n-p)) / (SST/(n-1))
        fm.r2_adj = 1.0 - ((sse / dof_err) / (sst / dof_tot));
      }
    }

    return fm;
  }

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

} // namespace calibfit
