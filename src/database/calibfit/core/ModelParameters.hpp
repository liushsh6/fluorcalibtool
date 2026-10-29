#pragma once
// Transport-free, fixed-capacity fitting coefficient storage.
// The float precision matches fitting.proto and existing numeric behavior.
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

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
