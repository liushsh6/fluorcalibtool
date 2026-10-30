#pragma once
#include "Domain.hpp"
#include "../iface/FittingEnumDef.hpp"
#include "../solvers/Inverse.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace calibfit {
namespace core {

// Fixed-size coefficients are independent of PC protobuf, MCU nanopb and Qt.
// Existing fitting serialization stores float values, so floating coefficients
// retain the wire precision. All arithmetic is evaluated in double.
struct Segment {
  float x0 = 0.f;
  std::array<float,6> coefficients{};
  unsigned coefficient_count = 0;
};

struct Parameters {
  std::array<float,5> scalars{};
  unsigned scalar_count = 0;
  unsigned degree = 0;
  std::array<Segment,15> segments{};
  unsigned segment_count = 0;
};

class FitResult {
public:
  FitResult() = default;

  static bool from_parameters(FittingAlgo algo, Domain domain,
                              const Parameters& params, FitResult& out) {
    if (!domain.valid()) return false;
    const int tag=static_cast<int>(algo);
    if (tag<1 || tag>13) return false;
    const bool piecewise=(algo==FittingAlgo::SplineCubic ||
                          algo==FittingAlgo::MultiLine || algo==FittingAlgo::Poly);
    if (!piecewise) {
      const unsigned needed=
          (algo==FittingAlgo::Linear || algo==FittingAlgo::Log ||
           algo==FittingAlgo::Exp || algo==FittingAlgo::Power) ? 2 :
          (algo==FittingAlgo::Hill || algo==FittingAlgo::Logist3P) ? 3 :
          (algo==FittingAlgo::Logist4P || algo==FittingAlgo::MMF) ? 4 : 5;
      if (params.scalar_count!=needed || params.segment_count) return false;
      for (unsigned i=0;i<needed;++i)
        if (!std::isfinite(params.scalars[i])) return false;
    } else {
      const unsigned max_segments=algo==FittingAlgo::SplineCubic?15:12;
      if (params.scalar_count || params.segment_count<1 ||
          params.segment_count>max_segments) return false;
      if (algo==FittingAlgo::Poly && (params.degree<2 || params.degree>5))
        return false;
      const unsigned n=algo==FittingAlgo::Poly?params.degree+1:
                       (algo==FittingAlgo::MultiLine?2:4);
      for (unsigned i=0;i<params.segment_count;++i) {
        const auto& seg=params.segments[i];
        if (!std::isfinite(seg.x0) || seg.coefficient_count!=n ||
            (i>0 && !(seg.x0>params.segments[i-1].x0)))
          return false;
        for (unsigned j=0;j<n;++j)
          if (!std::isfinite(seg.coefficients[j])) return false;
      }
    }
    FitResult candidate;
    candidate.algo_=algo;
    candidate.domain_=domain;
    candidate.params_=params;
    candidate.valid_=true;
    out=candidate;  // Publish only a fully validated result.
    return true;
  }

  bool valid() const { return valid_; }
  FittingAlgo algo() const { return algo_; }
  Domain domain() const { return domain_; }
  const Parameters& parameters() const { return params_; }

  double forward(double x) const {
    const double nan=std::numeric_limits<double>::quiet_NaN();
    if (!valid_ || !std::isfinite(x)) return nan;
    const auto& v=params_.scalars;
    // Keep this read-only snapshot consistent with ModelCRTP::forward:
    // finite coefficients and inputs can still produce an overflowing result.
    const double result = [&]() -> double {
    switch(algo_) {
      case FittingAlgo::Linear: return double(v[0])*x+double(v[1]);
      case FittingAlgo::Log:
        return x>0 ? double(v[0])+double(v[1])*std::log(x) : nan;
      case FittingAlgo::Exp: return double(v[0])*std::exp(double(v[1])*x);
      case FittingAlgo::Power:
        return x<=0 ? (v[1]>0 ? 0.:nan) :
          double(v[0])*std::pow(x,double(v[1]));
      case FittingAlgo::Hill: {
        if (!(v[0]>0 && v[1]>0 && v[2]>0)) return nan;
        if (x<=0) return 0.;
        const double t=std::max(-50.,std::min(50.,double(v[1])*
                                (std::log(double(v[2]))-std::log(x))));
        return double(v[0])/(1.+std::exp(t));
      }
      case FittingAlgo::Logist3P: {
        if (!(v[0]>0 && v[1]>0 && v[2]>0)) return nan;
        x=domain_.clamp(x);
        const double t=std::max(-50.,std::min(50.,
                         std::log(double(v[1]))-double(v[2])*x));
        return double(v[0])/(1.+std::exp(t));
      }
      case FittingAlgo::Logist4P: {
        x=domain_.clamp(x);
        if (!(x>=0) || !(v[1]>0) || (x==0 && !(v[2]>0))) return nan;
        // Wire parameters are (a, scale c, exponent b, d).
        return double(v[3])+(double(v[0])-double(v[3]))/
          (1.+std::pow(x/double(v[1]),double(v[2])));
      }
      case FittingAlgo::Logist5P: {
        // Wire parameters are K, A, B, C, R.
        if (x==0) return double(v[4]);
        if (x<=0) return nan;
        const double z=double(v[1])+double(v[2])*std::log(x)+double(v[3])*x;
        return double(v[4])+double(v[0])/(1.+std::exp(-z));
      }
      case FittingAlgo::Exp5P: {
        if (x==0) return double(v[4]);
        if (x<=0) return nan;
        const double z=std::log(x);
        return double(v[4])+double(v[0])*std::exp(
          double(v[1])*z+double(v[2])*z*z+double(v[3])*z*z*z);
      }
      case FittingAlgo::MMF: {
        if (!(x>0) || !(v[1]>0) || !(v[3]>0)) return nan;
        x=domain_.clamp(x);
        const double p=std::exp(std::max(-50.,std::min(50.,
                            double(v[3])*std::log(x))));
        return (double(v[0])*v[1]+double(v[2])*p)/(double(v[1])+p);
      }
      case FittingAlgo::MultiLine:
      case FittingAlgo::SplineCubic:
      case FittingAlgo::Poly: {
        unsigned i=0;
        while (i+1<params_.segment_count &&
               x>=double(params_.segments[i+1].x0)) ++i;
        const Segment& seg=params_.segments[i];
        const double dx=x-double(seg.x0);
        if (algo_==FittingAlgo::MultiLine)
          return double(seg.coefficients[0])*x+double(seg.coefficients[1]);
        double y=double(seg.coefficients[seg.coefficient_count-1]);
        for (unsigned j=seg.coefficient_count-1;j-->0;)
          y=y*dx+double(seg.coefficients[j]);
        return y;
      }
    }
    return nan;
    }();
    return std::isfinite(result) ? result : nan;
  }

  // For models validated to be monotone over the calibrated domain.
  double inverse_monotone(double y) const {
    if (!valid_) return std::numeric_limits<double>::quiet_NaN();
    return solvers::inverse_monotone(
      [this](double x){return forward(x);},y,domain_);
  }

private:
  bool valid_=false;
  FittingAlgo algo_=FittingAlgo::Linear;
  Domain domain_{};
  Parameters params_{};
};

} // namespace core
} // namespace calibfit
