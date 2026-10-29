#pragma once
// Transport-free, fixed-capacity fitting coefficient storage.
// The float precision matches fitting.proto and existing numeric behavior.
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include "../iface/FittingEnumDef.hpp"

namespace calibfit {
namespace core {

struct ParamsLinear { float k=0.f, b=0.f; };
struct ParamsLog { float a=0.f,b=0.f; };
struct ParamsExp { float a=0.f,b=0.f; };
struct ParamsPower { float a=0.f,b=0.f; };
struct ParamsHill { float a=0.f,b=0.f,c=0.f; };
struct ParamsLogist3P { float a=0.f,b=0.f,c=0.f; };
struct ParamsLogist4P { float a=0.f,b=0.f,c=0.f,d=0.f; };
struct ParamsLogist5P { float k=0.f,a=0.f,b=0.f,c=0.f,r=0.f; };
struct ParamsExp5P { float a=0.f,b=0.f,c=0.f,d=0.f,e=0.f; };
struct ParamsMMF { float a=0.f,b=0.f,c=0.f,d=0.f; };

struct ParamsSplineCubic {
  struct Segment { float x0=0.f,a=0.f,b=0.f,c=0.f,d=0.f; };
  std::array<Segment,15> segs{};
  std::size_t segs_count=0;
};

struct ParamsMultiLine {
  struct Segment { float x0=0.f,k=0.f,b=0.f; };
  std::array<Segment,12> segs{};
  std::size_t segs_count=0;
};

struct ParamsPoly {
  struct Segment {
    float x0=0.f;
    std::array<float,6> coeffs{};
    std::size_t coeffs_count=0;
  };
  std::array<Segment,12> segs{};
  std::size_t segs_count=0;
  std::uint32_t degree=0;
};

static_assert(std::is_trivially_copyable<ParamsPoly>::value,
              "MCU fit parameters must remain trivially copyable");
static_assert(sizeof(ParamsPoly)<512,
              "MCU polynomial storage exceeded its capacity budget");
static_assert(sizeof(ParamsSplineCubic)<512,
              "MCU spline storage exceeded its capacity budget");

} // namespace core
} // namespace calibfit

// Native coefficient accessors shared by all algorithm implementations.
// Macros retained temporarily to avoid altering numerical expressions.
#define CF_PB_SET(x,f,v) ((x).f=(v))
#define CF_PB_GET(x,f) ((x).f)
#define CF_PB_CLEAR_REPEATED(x,f) ((x).f##_count=0)
#define CF_PB_REPEATED_CAPACITY(x,f) ((x).f.size())
#define CF_PB_ADD_SCALAR(x,f,v) do { auto& q=(x); if(q.f##_count<q.f.size()) q.f[q.f##_count++]=(v); }while(0)
#define CF_PB_ADD_MESSAGE(x,f) (((x).f##_count<(x).f.size()) ? &((x).f[(x).f##_count++]) : nullptr)
#define CF_PB_REPEATED_SIZE(x,f) (static_cast<int>((x).f##_count))
#define CF_PB_REPEATED_AT(x,f,i) ((x).f[i])
#define CF_PB_RESERVE_REPEATED(x,f,n) do{(void)(x);(void)(n);}while(0)

// Implemented in codec/ModelSerialization.cpp for PC protobuf and nanopb.
// Neither this API nor its owning model types contain protocol details.
namespace calibfit {
namespace codec_detail {
bool serialize_params(FittingAlgo algo,const void* params,
                      std::uint8_t* bytes,std::size_t capacity,std::size_t* written);
bool parse_params(FittingAlgo algo,void* params,
                  const std::uint8_t* bytes,std::size_t size);
} // namespace codec_detail
} // namespace calibfit
