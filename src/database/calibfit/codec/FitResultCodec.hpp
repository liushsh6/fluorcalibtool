#pragma once
#include "../core/FitResult.hpp"
#include "fitting.pb.h"

// One adapter for both generated protobuf variants: the mathematical result
// contains only fixed-capacity POD parameters, never a generated message.
#if defined(PB_PROTO_HEADER_VERSION)
#define FR_METHOD(f) ((f).method)
#define FR_LOW(f) ((f).lineMin)
#define FR_HIGH(f) ((f).lineMax)
#define FR_HAS(f,n) ((f).which_params==fluor_Fitting_##n##_tag)
#define FR_PARAM(f,n) ((f).params.n)
#define FR_GET(p,n) ((p).n)
#define FR_COUNT(p,n) ((p).n##_count)
#define FR_AT(p,n,i) ((p).n[i])
#else
#define FR_METHOD(f) ((f).method())
#define FR_LOW(f) ((f).linemin())
#define FR_HIGH(f) ((f).linemax())
#define FR_HAS(f,n) ((f).has_##n())
#define FR_PARAM(f,n) ((f).n())
#define FR_GET(p,n) ((p).n())
#define FR_COUNT(p,n) ((p).n##_size())
#define FR_AT(p,n,i) ((p).n(int(i)))
#endif

namespace calibfit {
namespace codec {

#if defined(PB_PROTO_HEADER_VERSION)
using WireFitting=fluor_Fitting;
#else
using WireFitting=fluor::Fitting;
#endif

inline bool decode_fit_result(const WireFitting& fitting,
                              core::FitResult& output) {
  const auto algo=static_cast<FittingAlgo>(FR_METHOD(fitting));
  core::Parameters data{};
  switch(algo) {
    case FittingAlgo::Linear: {
      if (!FR_HAS(fitting,linear)) return false;
      const auto& p=FR_PARAM(fitting,linear);
      data.scalar_count=2;
      data.scalars[0]=FR_GET(p,k); data.scalars[1]=FR_GET(p,b);
      break;
    }
    case FittingAlgo::Log: {
      if (!FR_HAS(fitting,log)) return false;
      const auto& p=FR_PARAM(fitting,log);
      data.scalar_count=2;
      data.scalars[0]=FR_GET(p,a); data.scalars[1]=FR_GET(p,b);
      break;
    }
    case FittingAlgo::Exp: {
      if (!FR_HAS(fitting,exp)) return false;
      const auto& p=FR_PARAM(fitting,exp);
      data.scalar_count=2;
      data.scalars[0]=FR_GET(p,a); data.scalars[1]=FR_GET(p,b);
      break;
    }
    case FittingAlgo::Power: {
      if (!FR_HAS(fitting,power)) return false;
      const auto& p=FR_PARAM(fitting,power);
      data.scalar_count=2;
      data.scalars[0]=FR_GET(p,a); data.scalars[1]=FR_GET(p,b);
      break;
    }
    case FittingAlgo::Hill: {
      if (!FR_HAS(fitting,hill)) return false;
      const auto& p=FR_PARAM(fitting,hill);
      data.scalar_count=3;
      data.scalars[0]=FR_GET(p,a); data.scalars[1]=FR_GET(p,b);
      data.scalars[2]=FR_GET(p,c);
      break;
    }
    case FittingAlgo::Logist3P: {
      if (!FR_HAS(fitting,logist3p)) return false;
      const auto& p=FR_PARAM(fitting,logist3p);
      data.scalar_count=3;
      data.scalars[0]=FR_GET(p,a); data.scalars[1]=FR_GET(p,b);
      data.scalars[2]=FR_GET(p,c);
      break;
    }
    case FittingAlgo::Logist4P: {
      if (!FR_HAS(fitting,logist4p)) return false;
      const auto& p=FR_PARAM(fitting,logist4p);
      data.scalar_count=4;
      data.scalars[0]=FR_GET(p,a); data.scalars[1]=FR_GET(p,b);
      data.scalars[2]=FR_GET(p,c); data.scalars[3]=FR_GET(p,d);
      break;
    }
    case FittingAlgo::Logist5P: {
      if (!FR_HAS(fitting,logist5p)) return false;
      const auto& p=FR_PARAM(fitting,logist5p);
      data.scalar_count=5;
      data.scalars[0]=FR_GET(p,k); data.scalars[1]=FR_GET(p,a);
      data.scalars[2]=FR_GET(p,b); data.scalars[3]=FR_GET(p,c);
      data.scalars[4]=FR_GET(p,r);
      break;
    }
    case FittingAlgo::Exp5P: {
      if (!FR_HAS(fitting,exp5p)) return false;
      const auto& p=FR_PARAM(fitting,exp5p);
      data.scalar_count=5;
      data.scalars[0]=FR_GET(p,a); data.scalars[1]=FR_GET(p,b);
      data.scalars[2]=FR_GET(p,c); data.scalars[3]=FR_GET(p,d);
      data.scalars[4]=FR_GET(p,e);
      break;
    }
    case FittingAlgo::MMF: {
      if (!FR_HAS(fitting,mmf)) return false;
      const auto& p=FR_PARAM(fitting,mmf);
      data.scalar_count=4;
      data.scalars[0]=FR_GET(p,a); data.scalars[1]=FR_GET(p,b);
      data.scalars[2]=FR_GET(p,c); data.scalars[3]=FR_GET(p,d);
      break;
    }
    case FittingAlgo::MultiLine: {
      if (!FR_HAS(fitting,multiline)) return false;
      const auto& p=FR_PARAM(fitting,multiline);
      const auto count=FR_COUNT(p,segs);
      if (count<1 || count>12) return false;
      data.segment_count=unsigned(count);
      for (unsigned i=0;i<data.segment_count;++i) {
        const auto& seg=FR_AT(p,segs,i);
        auto& dst=data.segments[i];
        dst.x0=FR_GET(seg,x0);
        dst.coefficient_count=2;
        dst.coefficients[0]=FR_GET(seg,k);
        dst.coefficients[1]=FR_GET(seg,b);
      }
      break;
    }
    case FittingAlgo::SplineCubic: {
      if (!FR_HAS(fitting,spline)) return false;
      const auto& p=FR_PARAM(fitting,spline);
      const auto count=FR_COUNT(p,segs);
      if (count<1 || count>15) return false;
      data.segment_count=unsigned(count);
      for (unsigned i=0;i<data.segment_count;++i) {
        const auto& seg=FR_AT(p,segs,i);
        auto& dst=data.segments[i];
        dst.x0=FR_GET(seg,x0);
        dst.coefficient_count=4;
        // Polynomial ascending powers: c + b*dx + a*dx^2 + d*dx^3.
        dst.coefficients[0]=FR_GET(seg,c);
        dst.coefficients[1]=FR_GET(seg,b);
        dst.coefficients[2]=FR_GET(seg,a);
        dst.coefficients[3]=FR_GET(seg,d);
      }
      break;
    }
    case FittingAlgo::Poly: {
      if (!FR_HAS(fitting,poly)) return false;
      const auto& p=FR_PARAM(fitting,poly);
      const auto count=FR_COUNT(p,segs);
      if (count<1 || count>12) return false;
      data.segment_count=unsigned(count);
      data.degree=unsigned(FR_GET(p,degree));
      if (data.degree<2 || data.degree>5) return false;
      for (unsigned i=0;i<data.segment_count;++i) {
        const auto& seg=FR_AT(p,segs,i);
        if (FR_COUNT(seg,coeffs)!=int(data.degree+1)) return false;
        auto& dst=data.segments[i];
        dst.x0=FR_GET(seg,x0);
        dst.coefficient_count=data.degree+1;
        for (unsigned j=0;j<dst.coefficient_count;++j)
          dst.coefficients[j]=FR_AT(seg,coeffs,j);
      }
      break;
    }
    default: return false;
  }
  return core::FitResult::from_parameters(
      algo,core::Domain{double(FR_LOW(fitting)),double(FR_HIGH(fitting))},
      data,output);
}

} // namespace codec
} // namespace calibfit

#undef FR_METHOD
#undef FR_LOW
#undef FR_HIGH
#undef FR_HAS
#undef FR_PARAM
#undef FR_GET
#undef FR_COUNT
#undef FR_AT
