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

#if defined(PB_PROTO_HEADER_VERSION)
#define FR_RESET(f) ((f)=fluor_Fitting{})
#define FR_WRITE_METHOD(f,v) ((f).method=(v))
#define FR_WRITE_LOW(f,v) ((f).lineMin=(v))
#define FR_WRITE_HIGH(f,v) ((f).lineMax=(v))
#define FR_MUTABLE(f,n) ((f).params.n)
#define FR_ENABLE(f,n) ((f).which_params=fluor_Fitting_##n##_tag)
#define FR_SET(p,n,v) ((p).n=(v))
#define FR_NEW_SEG(p) (&(p).segs[(p).segs_count++])
#define FR_ADD_COEFF(p,v) ((p).coeffs[(p).coeffs_count++]=(v))
#else
#define FR_RESET(f) ((f).Clear())
#define FR_WRITE_METHOD(f,v) ((f).set_method(v))
#define FR_WRITE_LOW(f,v) ((f).set_linemin(v))
#define FR_WRITE_HIGH(f,v) ((f).set_linemax(v))
#define FR_MUTABLE(f,n) (*(f).mutable_##n())
#define FR_ENABLE(f,n) ((void)0)
#define FR_SET(p,n,v) ((p).set_##n(v))
#define FR_NEW_SEG(p) ((p).add_segs())
#define FR_ADD_COEFF(p,v) ((p).add_coeffs(v))
#endif

// Encode a validated, protobuf-independent result into either generated
// transport. The result never retains a reference to output or heap storage.
inline bool encode_fit_result(const core::FitResult& result,
                              WireFitting& output) {
  if (!result.valid()) return false;
  const auto domain=result.domain();
  // Immutable results may have a wider double domain than the wire's
  // float endpoints. Reject both overflow and nonzero intervals rounded
  // to equal float limits; do not modify output on validation failure.
  if (!domain.representable_as_float()) return false;
  const float low=float(domain.low),high=float(domain.high);
  const auto& p=result.parameters();
  FR_RESET(output);
  FR_WRITE_METHOD(output,int(result.algo()));
  FR_WRITE_LOW(output,low);
  FR_WRITE_HIGH(output,high);
  switch(result.algo()) {
    case FittingAlgo::Linear: {
      auto& x=FR_MUTABLE(output,linear);
      FR_ENABLE(output,linear);
      FR_SET(x,k,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      break;
    }
    case FittingAlgo::Log: {
      auto& x=FR_MUTABLE(output,log);
      FR_ENABLE(output,log);
      FR_SET(x,a,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      break;
    }
    case FittingAlgo::Exp: {
      auto& x=FR_MUTABLE(output,exp);
      FR_ENABLE(output,exp);
      FR_SET(x,a,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      break;
    }
    case FittingAlgo::Power: {
      auto& x=FR_MUTABLE(output,power);
      FR_ENABLE(output,power);
      FR_SET(x,a,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      break;
    }
    case FittingAlgo::Hill: {
      auto& x=FR_MUTABLE(output,hill);
      FR_ENABLE(output,hill);
      FR_SET(x,a,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      FR_SET(x,c,p.scalars[2]);
      break;
    }
    case FittingAlgo::Logist3P: {
      auto& x=FR_MUTABLE(output,logist3p);
      FR_ENABLE(output,logist3p);
      FR_SET(x,a,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      FR_SET(x,c,p.scalars[2]);
      break;
    }
    case FittingAlgo::Logist4P: {
      auto& x=FR_MUTABLE(output,logist4p);
      FR_ENABLE(output,logist4p);
      FR_SET(x,a,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      FR_SET(x,c,p.scalars[2]); FR_SET(x,d,p.scalars[3]);
      break;
    }
    case FittingAlgo::Logist5P: {
      auto& x=FR_MUTABLE(output,logist5p);
      FR_ENABLE(output,logist5p);
      FR_SET(x,k,p.scalars[0]); FR_SET(x,a,p.scalars[1]);
      FR_SET(x,b,p.scalars[2]); FR_SET(x,c,p.scalars[3]);
      FR_SET(x,r,p.scalars[4]);
      break;
    }
    case FittingAlgo::Exp5P: {
      auto& x=FR_MUTABLE(output,exp5p);
      FR_ENABLE(output,exp5p);
      FR_SET(x,a,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      FR_SET(x,c,p.scalars[2]); FR_SET(x,d,p.scalars[3]);
      FR_SET(x,e,p.scalars[4]);
      break;
    }
    case FittingAlgo::MMF: {
      auto& x=FR_MUTABLE(output,mmf);
      FR_ENABLE(output,mmf);
      FR_SET(x,a,p.scalars[0]); FR_SET(x,b,p.scalars[1]);
      FR_SET(x,c,p.scalars[2]); FR_SET(x,d,p.scalars[3]);
      break;
    }
    case FittingAlgo::MultiLine: {
      auto& x=FR_MUTABLE(output,multiline);
      FR_ENABLE(output,multiline);
      for(unsigned i=0;i<p.segment_count;++i) {
        const auto& s=p.segments[i];
        auto* dst=FR_NEW_SEG(x);
        FR_SET(*dst,x0,s.x0);
        FR_SET(*dst,k,s.coefficients[0]);
        FR_SET(*dst,b,s.coefficients[1]);
      }
      break;
    }
    case FittingAlgo::SplineCubic: {
      auto& x=FR_MUTABLE(output,spline);
      FR_ENABLE(output,spline);
      for(unsigned i=0;i<p.segment_count;++i) {
        const auto& s=p.segments[i];
        auto* dst=FR_NEW_SEG(x);
        FR_SET(*dst,x0,s.x0);
        FR_SET(*dst,c,s.coefficients[0]);
        FR_SET(*dst,b,s.coefficients[1]);
        FR_SET(*dst,a,s.coefficients[2]);
        FR_SET(*dst,d,s.coefficients[3]);
      }
      break;
    }
    case FittingAlgo::Poly: {
      auto& x=FR_MUTABLE(output,poly);
      FR_ENABLE(output,poly);
      FR_SET(x,degree,p.degree);
      for(unsigned i=0;i<p.segment_count;++i) {
        const auto& s=p.segments[i];
        auto* dst=FR_NEW_SEG(x);
        FR_SET(*dst,x0,s.x0);
        for(unsigned j=0;j<s.coefficient_count;++j)
          FR_ADD_COEFF(*dst,s.coefficients[j]);
      }
      break;
    }
    default: return false;
  }
  return true;
}

#undef FR_RESET
#undef FR_WRITE_METHOD
#undef FR_WRITE_LOW
#undef FR_WRITE_HIGH
#undef FR_MUTABLE
#undef FR_ENABLE
#undef FR_SET
#undef FR_NEW_SEG
#undef FR_ADD_COEFF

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
