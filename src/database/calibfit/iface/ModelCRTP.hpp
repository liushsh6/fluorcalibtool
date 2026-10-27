// ==== ModelCRTP.hpp ====
#pragma once
#include "ICalibModel.hpp"
#include "ModelConcepts.hpp"

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

namespace calibfit {

struct ModelFactory;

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
  friend struct ModelFactory;

  calibfit::FittingAlgo algo() const override { return AlgoTag; }

  bool fit(const double *x, const double *y, size_t n) override {
    if (!x || !y)
      return false;
    const auto *self = static_cast<const Self *>(this);
    const size_t minPts = self->min_points();
    const size_t maxPts = self->max_points();
    if (n < minPts || n > maxPts)
      return false;
    // A calibration must use every displayed point; silently dropping bad
    // samples changes the regression and masks missing measurements.
    for (size_t i = 0; i < n; ++i)
      if (!std::isfinite(x[i]) || !std::isfinite(y[i])) return false;
    if (!static_cast<Self *>(this)->do_fit(x, y, n)) return false;
    // Some legacy optimizers report success even when the model becomes
    // undefined at an input point (overflow, singularity, bad parameters).
    for (size_t i = 0; i < n; ++i)
      if (!std::isfinite(static_cast<const Self *>(this)->eval_forward(x[i])))
        return false;
    return true;
  }

  double forward(double x) const override {
    return static_cast<const Self *>(this)->eval_forward(x);
  }

  double inverse(double y) const override {
    const double x = inverse_impl(
        y,
        std::integral_constant<bool, detail::has_eval_inverse<Self>::value>());

    // 所有模型统一处理：仅将有限反算结果截断到有效的线性范围。
    if (std::isfinite(x) && std::isfinite(m_lowLin) &&
        std::isfinite(m_highLin) && m_lowLin <= m_highLin)
      return clamp_value(x, m_lowLin, m_highLin);
    return x;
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

  bool calculateDeviationR(const double *x, const double *y, size_t n,
                           double &outR) const override {
    if (!x || !y || n < 2)
      return false;

    struct Sample {
      double observed;
      double predicted;
    };

    std::vector<Sample> samples;
    samples.reserve(n);

    double sumY = 0.0;
    for (size_t i = 0; i < n; ++i) {
      const double xi = x[i];
      const double yi = y[i];
      if (!std::isfinite(xi) || !std::isfinite(yi))
        continue;
      const double yHat = this->forward(xi);
      if (!std::isfinite(yHat))
        continue;
      samples.push_back(Sample{yi, yHat});
      sumY += yi;
    }

    if (samples.size() < 2)
      return false;

    const double meanY = sumY / static_cast<double>(samples.size());
    double sse = 0.0;
    double sst = 0.0;

    for (const auto &sample : samples) {
      const double resid = sample.observed - sample.predicted;
      sse += resid * resid;

      const double dy = sample.observed - meanY;
      sst += dy * dy;
    }

    if (sst <= 0.0 || !std::isfinite(sse) || !std::isfinite(sst))
      return false;

    double r2 = 1.0 - (sse / sst);
    if (!std::isfinite(r2))
      return false;

    if (r2 < 0.0)
      r2 = 0.0;
    if (r2 > 1.0)
      r2 = 1.0;

    outR = std::sqrt(r2);
    return std::isfinite(outR);
  }

  void set_linear_domain(double low, double high) override {
    m_lowLin = low;
    m_highLin = high;
  }

  double domain_low() const override { return m_lowLin; }
  double domain_high() const override { return m_highLin; }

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
