#ifndef CALIB_EMBEDDED_FITTING_HPP
#define CALIB_EMBEDDED_FITTING_HPP

#include "CalibIface.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <variant>

#if 0

namespace calib::embedded {

// Fixed-capacity configuration tuned for MCU targets.
struct Limits {
  static constexpr std::size_t max_points = 16;
  static constexpr std::size_t max_poly_degree = 6;         // degree ≤ 6
  static constexpr std::size_t max_multiline_segments = 8;  // piecewise segments
  static constexpr std::size_t max_spline_segments = 8;     // cubic spline spans
  static constexpr std::size_t max_proto_bytes = 512;       // raw proto buffer
  static constexpr int inverse_iterations = 60;             // bisection steps
};

template <class T, std::size_t Capacity>
struct StaticVector {
  std::size_t size = 0;
  std::array<T, Capacity> data{};

  bool push_back(const T& value) {
    if (size >= Capacity) return false;
    data[size++] = value;
    return true;
  }

  T& operator[](std::size_t idx) { return data[idx]; }
  const T& operator[](std::size_t idx) const { return data[idx]; }

  T* begin() { return data.data(); }
  const T* begin() const { return data.data(); }
  T* end() { return data.data() + size; }
  const T* end() const { return data.data() + size; }

  template <class Compare>
  void sort(Compare comp) {
    for (std::size_t i = 1; i < size; ++i) {
      T key = data[i];
      std::size_t j = i;
      while (j > 0 && comp(key, data[j - 1])) {
        data[j] = data[j - 1];
        --j;
      }
      data[j] = key;
    }
  }
};

struct SamplePoint {
  float solubility = 0.0f;
  float reactivity = 0.0f;
};

struct ParamsLinear {
  float k = 0.0f;
  float b = 0.0f;
};

struct ParamsLog {
  float a = 0.0f;
  float b = 0.0f;
};

struct ParamsExp {
  float a = 1.0f;
  float b = 0.0f;
};

struct ParamsPower {
  float a = 1.0f;
  float b = 1.0f;
};

struct ParamsHill {
  float a = 1.0f;
  float b = 1.0f;
  float c = 1.0f;
};

struct ParamsLogist3P {
  float a = 1.0f;
  float b = 1.0f;
  float c = 1.0f;
};

struct ParamsLogist4P {
  float a = 1.0f;
  float b = 1.0f;
  float c = 1.0f;
  float d = 0.0f;
};

struct ParamsLogist5P {
  float k = 1.0f;
  float a = 0.0f;
  float b = 0.0f;
  float c = 0.0f;
  float r = 0.0f;
};

struct ParamsExp5P {
  float a = 0.0f;
  float b = 0.0f;
  float c = 0.0f;
  float d = 0.0f;
  float e = 0.0f;
};

struct ParamsMMF {
  float a = 0.0f;
  float b = 0.0f;
  float c = 0.0f;
  float d = 0.0f;
};

struct ParamsPoly {
  std::uint32_t degree = 1;
  StaticVector<float, Limits::max_poly_degree + 1> coeffs;
};

struct MultiLineSegment {
  float x0 = 0.0f;
  float k = 0.0f;
  float b = 0.0f;
};

struct ParamsMultiLine {
  StaticVector<MultiLineSegment, Limits::max_multiline_segments> segments;
};

struct SplineSegment {
  float x0 = 0.0f;
  float a = 0.0f;
  float b = 0.0f;
  float c = 0.0f;
  float d = 0.0f;
};

struct ParamsSplineCubic {
  StaticVector<SplineSegment, Limits::max_spline_segments> segments;
};

using ParamVariant = std::variant<std::monostate, ParamsLinear, ParamsLog, ParamsExp,
                                  ParamsPower, ParamsHill, ParamsLogist3P,
                                  ParamsLogist4P, ParamsLogist5P, ParamsExp5P,
                                  ParamsMMF, ParamsPoly, ParamsMultiLine,
                                  ParamsSplineCubic>;

struct FittingModel {
  std::uint32_t id = 0;
  FiitingAlgo algo = FiitingAlgo::Linear;
  int method_raw = 0;
  StaticVector<SamplePoint, Limits::max_points> points;
  ParamVariant params{};
  float xmin = 0.0f;
  float xmax = 0.0f;
  float ymin = 0.0f;
  float ymax = 0.0f;
  std::array<std::uint8_t, Limits::max_proto_bytes> encoded{};
  std::size_t encoded_size = 0;
};

// === Proto ⇄ Model helpers ===
bool parse_from_proto(FittingModel& model, const std::uint8_t* buf, std::size_t len);
bool encode_to_proto(const FittingModel& model, std::uint8_t* buf, std::size_t cap,
                     std::size_t* out_len);

// === Evaluation helpers ===
bool forward(const FittingModel& model, double x, double& out);
bool inverse(const FittingModel& model, double y, double& out);
bool format_params(const FittingModel& model, char* out, std::size_t cap);

class EmbeddedCalibModel : public ICalibModel {
 public:
  EmbeddedCalibModel() = default;
  FiitingAlgo algo() const override { return m_model.algo; }

  bool fit(const double* x, const double* y, std::size_t n) override;
  double forward(double x) const override;
  double inverse(double y) const override;

  bool serialize(uint8_t* buf, size_t cap, size_t* out_len) const override;
  bool deserialize(const uint8_t* buf, size_t len) override;

  bool to_chars(char* out, size_t cap) const override;

  std::size_t min_points() const override { return 2; }

  const FittingModel& model() const { return m_model; }

 private:
  FittingModel m_model{};

  static bool limited_fit_linear(FittingModel& model, const double* x,
                                 const double* y, std::size_t n);
};

}  // namespace calib::embedded

#endif

#endif // CALIB_EMBEDDED_FITTING_HPP
