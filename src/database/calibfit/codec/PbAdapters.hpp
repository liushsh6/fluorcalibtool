#pragma once
#include "../core/ModelParameters.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include "fitting.pb.h"
#if defined(PB_PROTO_HEADER_VERSION)
extern "C" {
#include "pb.h"
#include "pb_encode.h"
#include "pb_decode.h"
}
#define CF_WIRE_TYPE(N) fluor_Params##N
#define CF_WIRE_GET(x,f) ((x).f)
#define CF_WIRE_SET(x,f,v) ((x).f=(v))
#define CF_WIRE_COUNT(x,f) ((x).f##_count)
#define CF_WIRE_AT(x,f,i) ((x).f[i])
#define CF_WIRE_NEW(x,f) (&(x).f[(x).f##_count++])
#define CF_WIRE_ADD(x,f,v) ((x).f[(x).f##_count++]=(v))
#else
#define CF_WIRE_TYPE(N) fluor::Params##N
#define CF_WIRE_GET(x,f) ((x).f())
#define CF_WIRE_SET(x,f,v) ((x).set_##f(v))
#define CF_WIRE_COUNT(x,f) ((x).f##_size())
#define CF_WIRE_AT(x,f,i) ((x).f(int(i)))
#define CF_WIRE_NEW(x,f) ((x).add_##f())
#define CF_WIRE_ADD(x,f,v) ((x).add_##f(v))
#endif

namespace calibfit {
namespace detail {
#if defined(PB_PROTO_HEADER_VERSION)
template<class W,const pb_msgdesc_t *Fields> struct IO {
 static bool serialize(const W& w,uint8_t* b,size_t cap,size_t* n) {
   if(!b || !cap)return false;
   auto stream=pb_ostream_from_buffer(b,cap);
   if(!pb_encode(&stream,Fields,&w))return false;
   if(n)*n=stream.bytes_written; return true;
 }
 static bool parse(W& w,const uint8_t* b,size_t n) {
   if(!b && n)return false; w={};
   auto stream=pb_istream_from_buffer(b,n);
   if(!pb_decode(&stream,Fields,&w))return false;
   // Unknown fields can make a nonempty proto3 payload decode into
   // all-zero recognized coefficients. Do not publish that as a fit.
   // Size only: no stack byte buffer or heap allocation required.
   pb_ostream_t sizing=PB_OSTREAM_SIZING;
   return pb_encode(&sizing,Fields,&w) && sizing.bytes_written>0;
 }
};
#else
template<class W> struct IO {
 static bool serialize(const W& w,uint8_t* b,size_t cap,size_t* n) {
   if(!b)return false;
   auto len=static_cast<size_t>(w.ByteSizeLong());
   if(len>cap || len>static_cast<size_t>(std::numeric_limits<int>::max()))return false;
   if(!w.SerializeToArray(b,int(len)))return false;
   if(n)*n=len;return true;
 }
 static bool parse(W& w,const uint8_t* b,size_t n) {
   if((!b && n)||n>static_cast<size_t>(std::numeric_limits<int>::max()))return false;
   if(!w.ParseFromArray(b,int(n)))return false;
   // C++ Protobuf preserves unknown fields, including when none of our
   // calibration coefficients were supplied. Ignore unknown-only payloads.
   w.DiscardUnknownFields();
   return w.ByteSizeLong()>0;
 }
};
#endif
template<class N,class W,class Converter,class WireIO> struct Adapter {
 using Params=N;
 static bool serialize(const N& n,uint8_t* b,size_t cap,size_t* len) {
   W w{};return Converter::write(n,w)&&WireIO::serialize(w,b,cap,len);
 }
 static bool parse(N& n,const uint8_t* b,size_t len) {
   W w{};N tmp{};
   if(!WireIO::parse(w,b,len)||!Converter::read(w,tmp))return false;
   n=tmp;return true;
 }
};
} // namespace detail

#define CF_READ_FIELD(f) p.f=CF_WIRE_GET(w,f); if(!std::isfinite(p.f))return false;
#define CF_WRITE_FIELD(f) if(!std::isfinite(p.f))return false; CF_WIRE_SET(w,f,p.f);
#define CF_CONVERTER(N,READ,WRITE) struct N##Converter { \
 using Native=core::Params##N; using Wire=CF_WIRE_TYPE(N); \
 static bool write(const Native& p,Wire& w) { WRITE return true; } \
 static bool read(const Wire& w,Native& out) { Native p{}; READ out=p;return true; } \
};
#define CF_FIELDS_2(N,a,b) CF_CONVERTER(N,CF_READ_FIELD(a) CF_READ_FIELD(b),CF_WRITE_FIELD(a) CF_WRITE_FIELD(b))
#define CF_FIELDS_3(N,a,b,c) CF_CONVERTER(N,CF_READ_FIELD(a) CF_READ_FIELD(b) CF_READ_FIELD(c),CF_WRITE_FIELD(a) CF_WRITE_FIELD(b) CF_WRITE_FIELD(c))
#define CF_FIELDS_4(N,a,b,c,d) CF_CONVERTER(N,CF_READ_FIELD(a) CF_READ_FIELD(b) CF_READ_FIELD(c) CF_READ_FIELD(d),CF_WRITE_FIELD(a) CF_WRITE_FIELD(b) CF_WRITE_FIELD(c) CF_WRITE_FIELD(d))
#define CF_FIELDS_5(N,a,b,c,d,e) CF_CONVERTER(N,CF_READ_FIELD(a) CF_READ_FIELD(b) CF_READ_FIELD(c) CF_READ_FIELD(d) CF_READ_FIELD(e),CF_WRITE_FIELD(a) CF_WRITE_FIELD(b) CF_WRITE_FIELD(c) CF_WRITE_FIELD(d) CF_WRITE_FIELD(e))
CF_FIELDS_2(Linear,k,b)
CF_FIELDS_2(Log,a,b)
CF_FIELDS_2(Exp,a,b)
CF_FIELDS_2(Power,a,b)
CF_FIELDS_3(Hill,a,b,c)
CF_FIELDS_3(Logist3P,a,b,c)
CF_FIELDS_4(Logist4P,a,b,c,d)
CF_FIELDS_5(Logist5P,k,a,b,c,r)
CF_FIELDS_5(Exp5P,a,b,c,d,e)
CF_FIELDS_4(MMF,a,b,c,d)
#undef CF_READ_FIELD
#undef CF_WRITE_FIELD
#undef CF_CONVERTER
#undef CF_FIELDS_2
#undef CF_FIELDS_3
#undef CF_FIELDS_4
#undef CF_FIELDS_5

#define CF_SEG_READ(f) dst.f=CF_WIRE_GET(src,f); if(!std::isfinite(dst.f))return false;
#define CF_SEG_WRITE(f) if(!std::isfinite(src.f))return false; CF_WIRE_SET(*dst,f,src.f);
#define CF_DEFINE_SEGS(N,CAP,READ,WRITE) struct N##Converter { \
 using Native=core::Params##N;using Wire=CF_WIRE_TYPE(N); \
 static bool read(const Wire& w,Native& out) { \
   Native p{}; const auto count=CF_WIRE_COUNT(w,segs); \
   if(count<1 || count>CAP)return false; p.segs_count=static_cast<std::size_t>(count); \
   for(std::size_t i=0;i<p.segs_count;++i) { \
     const auto& src=CF_WIRE_AT(w,segs,i);auto& dst=p.segs[i]; \
     READ \
     if(i && !(dst.x0>p.segs[i-1].x0))return false; \
   }out=p;return true; \
 } \
 static bool write(const Native& p,Wire& w) { \
   if(p.segs_count<1 || p.segs_count>CAP)return false; \
   for(std::size_t i=0;i<p.segs_count;++i) { \
     const auto& src=p.segs[i]; \
     if(i && !(src.x0>p.segs[i-1].x0))return false; \
     auto* dst=CF_WIRE_NEW(w,segs); \
     WRITE \
   }return true; \
 } \
};
CF_DEFINE_SEGS(SplineCubic,15,
  CF_SEG_READ(x0) CF_SEG_READ(a) CF_SEG_READ(b) CF_SEG_READ(c) CF_SEG_READ(d),
  CF_SEG_WRITE(x0) CF_SEG_WRITE(a) CF_SEG_WRITE(b) CF_SEG_WRITE(c) CF_SEG_WRITE(d))
CF_DEFINE_SEGS(MultiLine,12,
  CF_SEG_READ(x0) CF_SEG_READ(k) CF_SEG_READ(b),
  CF_SEG_WRITE(x0) CF_SEG_WRITE(k) CF_SEG_WRITE(b))
#undef CF_DEFINE_SEGS
#undef CF_SEG_READ
#undef CF_SEG_WRITE

struct PolyConverter {
 using Native=core::ParamsPoly;
 using Wire=CF_WIRE_TYPE(Poly);
 static bool read(const Wire& w,Native& out) {
   Native p{};
   p.degree=CF_WIRE_GET(w,degree);
   const auto count=CF_WIRE_COUNT(w,segs);
   if(count<1 || count>12 || p.degree<2 || p.degree>5)return false;
   p.segs_count=static_cast<std::size_t>(count);
   for(std::size_t i=0;i<p.segs_count;++i) {
     const auto& src=CF_WIRE_AT(w,segs,i);
     auto& dst=p.segs[i];dst.x0=CF_WIRE_GET(src,x0);
     if(!std::isfinite(dst.x0) || (i && !(dst.x0>p.segs[i-1].x0)))
       return false;
     if(CF_WIRE_COUNT(src,coeffs)!=p.degree+1)return false;
     dst.coeffs_count=p.degree+1;
     for(std::size_t j=0;j<dst.coeffs_count;++j) {
       dst.coeffs[j]=CF_WIRE_AT(src,coeffs,j);
       if(!std::isfinite(dst.coeffs[j]))return false;
     }
   }out=p;return true;
 }
 static bool write(const Native& p,Wire& w) {
   if(p.segs_count<1 || p.segs_count>12 || p.degree<2 || p.degree>5)return false;
   CF_WIRE_SET(w,degree,p.degree);
   for(std::size_t i=0;i<p.segs_count;++i) {
     const auto& src=p.segs[i];
     if(!std::isfinite(src.x0)||(i && !(src.x0>p.segs[i-1].x0))||
        src.coeffs_count!=p.degree+1)return false;
     auto* dst=CF_WIRE_NEW(w,segs);
     CF_WIRE_SET(*dst,x0,src.x0);
     for(std::size_t j=0;j<src.coeffs_count;++j) {
       if(!std::isfinite(src.coeffs[j]))return false;
       CF_WIRE_ADD(*dst,coeffs,src.coeffs[j]);
     }
   }return true;
 }
};

#if defined(PB_PROTO_HEADER_VERSION)
#define CF_ADAPTER(N,Alias) struct Alias : detail::Adapter< \
 core::Params##N,CF_WIRE_TYPE(N),N##Converter, \
 detail::IO<CF_WIRE_TYPE(N),fluor_Params##N##_fields>> {};
#else
#define CF_ADAPTER(N,Alias) struct Alias : detail::Adapter< \
 core::Params##N,CF_WIRE_TYPE(N),N##Converter, \
 detail::IO<CF_WIRE_TYPE(N)>> {};
#endif
CF_ADAPTER(Linear,LinearAdapter)
CF_ADAPTER(Log,LogAdapter)
CF_ADAPTER(Exp,ExpAdapter)
CF_ADAPTER(Power,PowerAdapter)
CF_ADAPTER(Hill,HillAdapter)
CF_ADAPTER(Logist3P,Logist3PAdapter)
CF_ADAPTER(Logist4P,Logist4PAdapter)
CF_ADAPTER(Logist5P,Logist5PAdapter)
CF_ADAPTER(Exp5P,Exp5PAdapter)
CF_ADAPTER(MMF,MMFAdapter)
CF_ADAPTER(SplineCubic,SplineAdapter)
CF_ADAPTER(MultiLine,MultiLineAdapter)
CF_ADAPTER(Poly,PolyAdapter)
#undef CF_ADAPTER
} // namespace calibfit

#undef CF_WIRE_TYPE
#undef CF_WIRE_GET
#undef CF_WIRE_SET
#undef CF_WIRE_COUNT
#undef CF_WIRE_AT
#undef CF_WIRE_NEW
#undef CF_WIRE_ADD
