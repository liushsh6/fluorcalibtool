// ==== ModelCRTP.hpp ====
#pragma once
#include "ICalibModel.hpp"
#include "ModelConcepts.hpp"
#include "../core/Domain.hpp"
#include "../core/Validation.hpp"
#include "../core/Metrics.hpp"
#include "../solvers/Inverse.hpp"

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

namespace calibfit {

struct ModelFactory;


template <class Derived, calibfit::FittingAlgo AlgoTag, class PbAdapter>
class ModelCRTP : public ICalibModel {
public:
  using Self = Derived;
  using Pb = typename PbAdapter::Pb;
  friend struct ModelFactory;

  calibfit::FittingAlgo algo() const override { return AlgoTag; }

  bool fit(const double *x, const double *y, size_t n) override {
    const auto *self = static_cast<const Self *>(this);
    if (!core::valid_samples(x,y,n,self->min_points(),self->max_points()))
      return false;
    // Preserve the last complete model when fit fails part-way through.
    const Pb oldParams = params_;
    const double oldLow=m_lowLin, oldHigh=m_highLin;
    bool ok=static_cast<Self *>(this)->do_fit(x,y,n);
    if (ok) {
      for (size_t i=0;i<n;++i)
        if (!std::isfinite(static_cast<const Self *>(this)->eval_forward(x[i]))) {
          ok=false; break;
        }
    }
    if (!ok) {
      params_=oldParams;
      m_lowLin=oldLow; m_highLin=oldHigh;
    }
    return ok;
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
    return core::deviation_r(x,y,n,
        [this](double value){ return forward(value); },outR);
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
    return solvers::inverse_monotone(
        [this](double value) {
          return static_cast<const Self *>(this)->eval_forward(value);
        }, y, core::Domain{m_lowLin,m_highLin},Limits::inverse_iterations);
  }

private:
  double m_lowLin = 0.0;
  double m_highLin = 1.0;

  Pb params_{};
};

} // namespace calibfit
