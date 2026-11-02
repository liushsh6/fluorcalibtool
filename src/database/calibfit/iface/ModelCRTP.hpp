// ==== ModelCRTP.hpp ====
#pragma once
#include "ICalibModel.hpp"
#include "ModelConcepts.hpp"
#include "../core/Domain.hpp"
#include "../core/ModelParameters.hpp"
#include "../core/Validation.hpp"
#include "../core/Metrics.hpp"

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

namespace calibfit {

struct ModelFactory;


template <class Derived, calibfit::FittingAlgo AlgoTag, class ParamsType>
class ModelCRTP : public ICalibModel {
public:
  using Self = Derived;
  using Params = ParamsType;
  friend struct ModelFactory;

  calibfit::FittingAlgo algo() const override { return AlgoTag; }
  bool ready() const override { return m_ready; }

  bool fit(const double *x, const double *y, size_t n) override {
    const auto *self = static_cast<const Self *>(this);
    if (!core::valid_samples(x,y,n,self->min_points(),self->max_points()))
      return false;
    // Preserve the last complete model when fit fails part-way through.
    const Params oldParams = params_;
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
    } else {
      m_ready=true;
    }
    return ok;
  }

  double forward(double x) const override {
    const double nan=std::numeric_limits<double>::quiet_NaN();
    if (!m_ready || !std::isfinite(x)) return nan;
    const double y=static_cast<const Self *>(this)->eval_forward(x);
    return std::isfinite(y) ? y : nan;
  }

  double inverse(double y) const override {
    // Invalid signals and nonfinite inverse results must not escape into
    // concentration displays. Preserve the last valid calibration domain.
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (!m_ready || !std::isfinite(y)) return nan;
    const double x = static_cast<const Self *>(this)->eval_inverse(y);
    if (!std::isfinite(x)) return nan;

    // All finite inverse results are clamped to the current calibration range.
    if (std::isfinite(m_lowLin) && std::isfinite(m_highLin) &&
        m_lowLin <= m_highLin)
      return clamp_value(x, m_lowLin, m_highLin);
    return x;
  }

  bool serialize(uint8_t *buf, size_t cap, size_t *out_len) const override {
    return m_ready &&
        codec_detail::serialize_params(AlgoTag,&params_,buf,cap,out_len);
  }

  bool deserialize(const uint8_t *buf, size_t len) override {
    // A proto3 empty message can decode into all-zero coefficients.
    // It is not evidence of a completed calibration. Reject absent,
    // oversized, and inconsistent buffers before calling any wire codec.
    if (!buf || len == 0 || len > Limits::max_proto_bytes)
      return false;
    Params tmp{};
    if (!codec_detail::parse_params(AlgoTag,&tmp,buf,len))
      return false;
    // Piecewise algorithms store their manual knots and degree as
    // derived-model configuration, not just fitted coefficient bytes.
    // Validate/adopt it before publishing the parsed coefficients.
    if constexpr (AlgoTag==FittingAlgo::SplineCubic ||
                  AlgoTag==FittingAlgo::MultiLine ||
                  AlgoTag==FittingAlgo::Poly) {
      if (!static_cast<Self*>(this)->restore_fit_configuration(tmp))
        return false;
    }
    params_ = tmp;
    m_ready = true;
    return true;
  }

  bool to_chars(char *out, size_t cap) const override {
    return m_ready && static_cast<const Self *>(this)->format_params(out,cap);
  }

  size_t min_points() const override { return 2; }

  bool calculateDeviationR(const double *x, const double *y, size_t n,
                           double &outR) const override {
    if (!m_ready) return false;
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
  Params &params() { return params_; }
  const Params &params() const { return params_; }

private:
  // An allocated model is not necessarily a completed calibration.
  // Only successful fitting or parameter decoding publishes usable values.
  bool m_ready = false;
  double m_lowLin = 0.0;
  double m_highLin = 1.0;

  Params params_{};
};

} // namespace calibfit
