#include "EmbeddedFitting.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <type_traits>

namespace calib::embedded {
namespace {

using std::uint8_t;
using std::uint32_t;
using std::uint64_t;

constexpr double kEpsilon = 1e-9;

float decode_float(uint32_t bits) {
  float value;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

uint32_t encode_float(float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  return bits;
}

struct ProtoReader {
  const uint8_t* cur;
  const uint8_t* end;

  ProtoReader(const uint8_t* data, std::size_t len) : cur(data), end(data + len) {}

  bool eof() const { return cur >= end; }
  std::size_t remaining() const { return static_cast<std::size_t>(end - cur); }

  bool read_varint(uint64_t& out) {
    out = 0;
    int shift = 0;
    while (cur < end && shift < 70) {
      uint8_t byte = *cur++;
      out |= uint64_t(byte & 0x7F) << shift;
      if ((byte & 0x80) == 0) return true;
      shift += 7;
    }
    return false;
  }

  bool read_key(uint32_t& field, uint8_t& wire) {
    uint64_t key = 0;
    if (!read_varint(key)) return false;
    field = static_cast<uint32_t>(key >> 3);
    wire = static_cast<uint8_t>(key & 0x07);
    return true;
  }

  bool read_fixed32(uint32_t& out) {
    if (remaining() < 4) return false;
    out = uint32_t(cur[0]) | (uint32_t(cur[1]) << 8) | (uint32_t(cur[2]) << 16) |
          (uint32_t(cur[3]) << 24);
    cur += 4;
    return true;
  }

  bool read_length(std::size_t& len, const uint8_t*& ptr) {
    uint64_t tmp = 0;
    if (!read_varint(tmp)) return false;
    if (tmp > remaining()) return false;
    len = static_cast<std::size_t>(tmp);
    ptr = cur;
    cur += len;
    return true;
  }

  bool skip_bytes(std::size_t len) {
    if (len > remaining()) return false;
    cur += len;
    return true;
  }

  bool skip_field(uint8_t wire) {
    switch (wire) {
      case 0: {
        uint64_t dummy = 0;
        return read_varint(dummy);
      }
      case 1:
        return skip_bytes(8);
      case 2: {
        std::size_t len = 0;
        const uint8_t* ptr = nullptr;
        return read_length(len, ptr);
      }
      case 5:
        return skip_bytes(4);
      default:
        return false;
    }
  }
};

struct ProtoOutput {
  uint8_t* buffer;
  std::size_t cap;
  std::size_t pos;
  bool counting;
  bool ok;

  ProtoOutput(uint8_t* buf, std::size_t capacity, bool cnt = false)
      : buffer(buf),
        cap(capacity),
        pos(0),
        counting(cnt || buf == nullptr),
        ok(true) {}

  std::size_t size() const { return pos; }
  bool emit(uint8_t byte) {
    if (!ok) return false;
    if (counting) {
      ++pos;
      return true;
    }
    if (pos >= cap) {
      ok = false;
      return false;
    }
    buffer[pos++] = byte;
    return true;
  }

  bool write_varint(uint64_t value) {
    do {
      uint8_t byte = static_cast<uint8_t>(value & 0x7F);
      value >>= 7;
      if (value) byte |= 0x80;
      if (!emit(byte)) return false;
    } while (value);
    return true;
  }

  bool write_key(uint32_t field, uint8_t wire) {
    uint64_t key = (uint64_t(field) << 3) | wire;
    return write_varint(key);
  }

  bool write_fixed32(uint32_t value) {
    return emit(static_cast<uint8_t>(value & 0xFF)) &&
           emit(static_cast<uint8_t>((value >> 8) & 0xFF)) &&
           emit(static_cast<uint8_t>((value >> 16) & 0xFF)) &&
           emit(static_cast<uint8_t>((value >> 24) & 0xFF));
  }

  bool write_raw(const uint8_t* data, std::size_t len) {
    if (!write_varint(len)) return false;
    for (std::size_t i = 0; i < len; ++i) {
      if (!emit(data[i])) return false;
    }
    return true;
  }

  template <class Fn>
  bool write_message(uint32_t field, Fn fn) {
    ProtoOutput counter(nullptr, 0, true);
    if (!fn(counter) || !counter.ok) return false;
    if (!write_key(field, 2)) return false;
    if (!write_varint(counter.size())) return false;
    ProtoOutput payload(buffer ? buffer + pos : nullptr,
                        cap > pos ? cap - pos : 0, counting);
    if (!fn(payload) || !payload.ok) return false;
    pos += payload.size();
    return true;
  }
};

bool parse_point(ProtoReader& reader, SamplePoint& out) {
  while (!reader.eof()) {
    uint32_t field = 0;
    uint8_t wire = 0;
    if (!reader.read_key(field, wire)) return false;
    switch (field) {
      case 1: {
        if (wire != 5) return false;
        uint32_t bits = 0;
        if (!reader.read_fixed32(bits)) return false;
        out.solubility = decode_float(bits);
        break;
      }
      case 2: {
        if (wire != 5) return false;
        uint32_t bits = 0;
        if (!reader.read_fixed32(bits)) return false;
        out.reactivity = decode_float(bits);
        break;
      }
      default:
        if (!reader.skip_field(wire)) return false;
    }
  }
  return true;
}

template <class T>
bool parse_simple_float_msg(ProtoReader& reader, T& dst) {
  while (!reader.eof()) {
    uint32_t field = 0;
    uint8_t wire = 0;
    if (!reader.read_key(field, wire)) return false;
    if (wire != 5) return false;
    uint32_t bits = 0;
    if (!reader.read_fixed32(bits)) return false;
    switch (field) {
      case 1:
        dst.a = decode_float(bits);
        break;
      case 2:
        dst.b = decode_float(bits);
        break;
      case 3:
        if constexpr (std::is_same_v<T, ParamsHill> ||
                      std::is_same_v<T, ParamsLogist3P> ||
                      std::is_same_v<T, ParamsMMF>) {
          dst.c = decode_float(bits);
        } else if constexpr (std::is_same_v<T, ParamsLogist4P>) {
          dst.c = decode_float(bits);
        } else if constexpr (std::is_same_v<T, ParamsLogist5P>) {
          dst.c = decode_float(bits);
        } else if constexpr (std::is_same_v<T, ParamsExp5P>) {
          dst.c = decode_float(bits);
        } else {
          return false;
        }
        break;
      case 4:
        if constexpr (std::is_same_v<T, ParamsLogist4P>) {
          dst.d = decode_float(bits);
        } else if constexpr (std::is_same_v<T, ParamsLogist5P>) {
          dst.r = decode_float(bits);
        } else if constexpr (std::is_same_v<T, ParamsExp5P>) {
          dst.d = decode_float(bits);
        } else if constexpr (std::is_same_v<T, ParamsMMF>) {
          dst.d = decode_float(bits);
        } else {
          return false;
        }
        break;
      case 5:
        if constexpr (std::is_same_v<T, ParamsLogist5P>) {
          dst.k = decode_float(bits);
        } else if constexpr (std::is_same_v<T, ParamsExp5P>) {
          dst.e = decode_float(bits);
        } else {
          return false;
        }
        break;
      default:
        return reader.skip_field(wire);
    }
  }
  return true;
}

bool parse_logist5p(ProtoReader& reader, ParamsLogist5P& dst) {
  while (!reader.eof()) {
    uint32_t field = 0;
    uint8_t wire = 0;
    if (!reader.read_key(field, wire)) return false;
    if (field == 1 && wire == 5) {
      uint32_t bits = 0;
      if (!reader.read_fixed32(bits)) return false;
      dst.k = decode_float(bits);
    } else if (field == 2 && wire == 5) {
      uint32_t bits = 0;
      if (!reader.read_fixed32(bits)) return false;
      dst.a = decode_float(bits);
    } else if (field == 3 && wire == 5) {
      uint32_t bits = 0;
      if (!reader.read_fixed32(bits)) return false;
      dst.b = decode_float(bits);
    } else if (field == 4 && wire == 5) {
      uint32_t bits = 0;
      if (!reader.read_fixed32(bits)) return false;
      dst.c = decode_float(bits);
    } else if (field == 5 && wire == 5) {
      uint32_t bits = 0;
      if (!reader.read_fixed32(bits)) return false;
      dst.r = decode_float(bits);
    } else {
      if (!reader.skip_field(wire)) return false;
    }
  }
  return true;
}

bool parse_poly(ProtoReader& reader, ParamsPoly& dst) {
  while (!reader.eof()) {
    uint32_t field = 0;
    uint8_t wire = 0;
    if (!reader.read_key(field, wire)) return false;
    switch (field) {
      case 1: {
        uint64_t deg = 0;
        if (!reader.read_varint(deg)) return false;
        dst.degree = static_cast<uint32_t>(deg);
        if (dst.degree > Limits::max_poly_degree) return false;
        break;
      }
      case 2: {
        if (wire == 5) {
          uint32_t bits = 0;
          if (!reader.read_fixed32(bits)) return false;
          if (!dst.coeffs.push_back(decode_float(bits))) return false;
        } else if (wire == 2) {
          std::size_t len = 0;
          const uint8_t* ptr = nullptr;
          if (!reader.read_length(len, ptr)) return false;
          if (len % 4 != 0) return false;
          ProtoReader packed(ptr, len);
          while (!packed.eof()) {
            uint32_t bits = 0;
            if (!packed.read_fixed32(bits)) return false;
            if (!dst.coeffs.push_back(decode_float(bits))) return false;
          }
        } else {
          return false;
        }
        break;
      }
      default:
        if (!reader.skip_field(wire)) return false;
    }
  }
  if (dst.coeffs.size == 0) {
    dst.coeffs.push_back(0.0f);
    dst.degree = 0;
  }
  if (dst.degree + 1 > dst.coeffs.size) {
    dst.degree = static_cast<uint32_t>(dst.coeffs.size - 1);
  }
  return true;
}

bool parse_multiline(ProtoReader& reader, ParamsMultiLine& dst) {
  while (!reader.eof()) {
    uint32_t field = 0;
    uint8_t wire = 0;
    if (!reader.read_key(field, wire)) return false;
    if (field != 1 || wire != 2) {
      if (!reader.skip_field(wire)) return false;
      continue;
    }
    std::size_t len = 0;
    const uint8_t* ptr = nullptr;
    if (!reader.read_length(len, ptr)) return false;
    ProtoReader seg_reader(ptr, len);
    MultiLineSegment seg;
    while (!seg_reader.eof()) {
      uint32_t f = 0;
      uint8_t w = 0;
      if (!seg_reader.read_key(f, w)) return false;
      if (w != 5) return false;
      uint32_t bits = 0;
      if (!seg_reader.read_fixed32(bits)) return false;
      switch (f) {
        case 1:
          seg.x0 = decode_float(bits);
          break;
        case 2:
          seg.k = decode_float(bits);
          break;
        case 3:
          seg.b = decode_float(bits);
          break;
        default:
          return false;
      }
    }
    if (!dst.segments.push_back(seg)) return false;
  }
  if (dst.segments.size > 1) {
    dst.segments.sort([](const MultiLineSegment& lhs, const MultiLineSegment& rhs) {
      return lhs.x0 < rhs.x0;
    });
  }
  return dst.segments.size > 0;
}

bool parse_spline(ProtoReader& reader, ParamsSplineCubic& dst) {
  while (!reader.eof()) {
    uint32_t field = 0;
    uint8_t wire = 0;
    if (!reader.read_key(field, wire)) return false;
    if (field != 1 || wire != 2) {
      if (!reader.skip_field(wire)) return false;
      continue;
    }
    std::size_t len = 0;
    const uint8_t* ptr = nullptr;
    if (!reader.read_length(len, ptr)) return false;
    ProtoReader seg_reader(ptr, len);
    SplineSegment seg;
    while (!seg_reader.eof()) {
      uint32_t f = 0;
      uint8_t w = 0;
      if (!seg_reader.read_key(f, w)) return false;
      if (w != 5) return false;
      uint32_t bits = 0;
      if (!seg_reader.read_fixed32(bits)) return false;
      switch (f) {
        case 1:
          seg.x0 = decode_float(bits);
          break;
        case 2:
          seg.a = decode_float(bits);
          break;
        case 3:
          seg.b = decode_float(bits);
          break;
        case 4:
          seg.c = decode_float(bits);
          break;
        case 5:
          seg.d = decode_float(bits);
          break;
        default:
          return false;
      }
    }
    if (!dst.segments.push_back(seg)) return false;
  }
  if (dst.segments.size > 1) {
    dst.segments.sort([](const SplineSegment& lhs, const SplineSegment& rhs) {
      return lhs.x0 < rhs.x0;
    });
  }
  return dst.segments.size > 0;
}

double horner_eval(const ParamsPoly& params, double x) {
  if (params.coeffs.size == 0) return 0.0;
  std::size_t deg = std::min<std::size_t>(params.coeffs.size - 1, params.degree);
  double result = params.coeffs[deg];
  for (std::size_t i = deg; i-- > 0;) {
    result = result * x + params.coeffs[i];
  }
  return result;
}

const MultiLineSegment& choose_multiline_segment(const ParamsMultiLine& params,
                                                 double x) {
  const auto& segs = params.segments;
  std::size_t idx = 0;
  for (std::size_t i = 0; i < segs.size; ++i) {
    const double x0 = segs[i].x0;
    const double x1 =
        (i + 1 < segs.size) ? segs[i + 1].x0 : std::numeric_limits<double>::infinity();
    if (x < segs[0].x0) {
      idx = 0;
      break;
    }
    if (x >= x0 && x < x1) {
      idx = i;
      break;
    }
    idx = segs.size - 1;
  }
  return segs[idx];
}

const SplineSegment& choose_spline_segment(const ParamsSplineCubic& params,
                                           double x) {
  const auto& segs = params.segments;
  std::size_t idx = 0;
  for (std::size_t i = 0; i < segs.size; ++i) {
    const double x0 = segs[i].x0;
    const double x1 =
        (i + 1 < segs.size) ? segs[i + 1].x0 : std::numeric_limits<double>::infinity();
    if (x < segs[0].x0) {
      idx = 0;
      break;
    }
    if (x >= x0 && x < x1) {
      idx = i;
      break;
    }
    idx = segs.size - 1;
  }
  return segs[idx];
}

bool compute_stats(FittingModel& model) {
  if (model.points.size > 0) {
    model.points.sort([](const SamplePoint& lhs, const SamplePoint& rhs) {
      return lhs.solubility < rhs.solubility;
    });
    model.xmin = model.points[0].solubility;
    model.xmax = model.points[model.points.size - 1].solubility;
    model.ymin = model.points[0].reactivity;
    model.ymax = model.points[0].reactivity;
    for (const auto& pt : model.points) {
      model.ymin = std::min(model.ymin, pt.reactivity);
      model.ymax = std::max(model.ymax, pt.reactivity);
    }
  } else {
    model.xmin = 0.0f;
    model.xmax = 0.0f;
    model.ymin = 0.0f;
    model.ymax = 0.0f;
  }
  return true;
}

bool evaluate_impl(const FittingModel& model, double x, double& out) {
  bool ok = true;
  double value = std::visit(
      [&](auto&& param) -> double {
        using T = std::decay_t<decltype(param)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
          ok = false;
          return 0.0;
        } else if constexpr (std::is_same_v<T, ParamsLinear>) {
          return double(param.k) * x + double(param.b);
        } else if constexpr (std::is_same_v<T, ParamsLog>) {
          if (!(x > 0.0)) {
            ok = false;
            return 0.0;
          }
          return double(param.a) + double(param.b) * std::log(x);
        } else if constexpr (std::is_same_v<T, ParamsExp>) {
          return double(param.a) * std::exp(double(param.b) * x);
        } else if constexpr (std::is_same_v<T, ParamsPower>) {
          if (x < 0.0) {
            ok = false;
            return 0.0;
          }
          return double(param.a) * std::pow(x, double(param.b));
        } else if constexpr (std::is_same_v<T, ParamsHill>) {
          if (x < 0.0) {
            ok = false;
            return 0.0;
          }
          const double xb = std::pow(x, double(param.b));
          const double cb = std::pow(double(param.c), double(param.b));
          const double denom = cb + xb;
          if (std::fabs(denom) < kEpsilon) {
            ok = false;
            return 0.0;
          }
          return double(param.a) * xb / denom;
        } else if constexpr (std::is_same_v<T, ParamsLogist3P>) {
          const double ex = std::exp(-double(param.c) * x);
          return double(param.a) / (1.0 + double(param.b) * ex);
        } else if constexpr (std::is_same_v<T, ParamsLogist4P>) {
          if (std::fabs(param.c) < kEpsilon) {
            ok = false;
            return 0.0;
          }
          const double ratio = x / double(param.c);
          const double denom = 1.0 + std::pow(std::fabs(ratio), double(param.b)) *
                                         ((ratio < 0.0 && std::fmod(double(param.b), 2.0) != 0.0)
                                              ? -1.0
                                              : 1.0);
          if (std::fabs(denom) < kEpsilon) {
            ok = false;
            return 0.0;
          }
          return (double(param.a) - double(param.d)) / denom + double(param.d);
        } else if constexpr (std::is_same_v<T, ParamsLogist5P>) {
          if (!(x > 0.0)) {
            ok = false;
            return 0.0;
          }
          const double z =
              double(param.a) + double(param.b) * std::log(x) + double(param.c) * x;
          const double denom = 1.0 + std::exp(-z);
          return double(param.r) + double(param.k) / denom;
        } else if constexpr (std::is_same_v<T, ParamsExp5P>) {
          if (!(x > 0.0)) {
            ok = false;
            return 0.0;
          }
          const double lx = std::log(x);
          const double exponent =
              double(param.b) * lx + double(param.c) * lx * lx +
              double(param.d) * lx * lx * lx;
          const double base = std::exp(exponent);
          return double(param.e) + double(param.a) * base;
        } else if constexpr (std::is_same_v<T, ParamsMMF>) {
          if (x < 0.0) {
            ok = false;
            return 0.0;
          }
          const double xd = std::pow(x, double(param.d));
          const double denom = double(param.b) + xd;
          if (std::fabs(denom) < kEpsilon) {
            ok = false;
            return 0.0;
          }
          return (double(param.a) * double(param.b) + double(param.c) * xd) / denom;
        } else if constexpr (std::is_same_v<T, ParamsPoly>) {
          return horner_eval(param, x);
        } else if constexpr (std::is_same_v<T, ParamsMultiLine>) {
          if (param.segments.size == 0) {
            ok = false;
            return 0.0;
          }
          const auto& seg = choose_multiline_segment(param, x);
          return double(seg.k) * x + double(seg.b);
        } else if constexpr (std::is_same_v<T, ParamsSplineCubic>) {
          if (param.segments.size == 0) {
            ok = false;
            return 0.0;
          }
          const auto& seg = choose_spline_segment(param, x);
          const double dx = x - double(seg.x0);
          return double(seg.c) + double(seg.b) * dx + double(seg.a) * dx * dx +
                 double(seg.d) * dx * dx * dx;
        }
      },
      model.params);
  if (!ok || !std::isfinite(value)) return false;
  out = value;
  return true;
}

bool bracket_from_points(const FittingModel& model, double y, double& lo,
                         double& hi) {
  if (model.points.size < 2) return false;
  for (std::size_t i = 1; i < model.points.size; ++i) {
    const double y0 = model.points[i - 1].reactivity;
    const double y1 = model.points[i].reactivity;
    if ((y0 <= y && y <= y1) || (y1 <= y && y <= y0)) {
      lo = model.points[i - 1].solubility;
      hi = model.points[i].solubility;
      if (lo > hi) std::swap(lo, hi);
      return true;
    }
  }
  return false;
}

bool solve_inverse(const FittingModel& model, double y, double lo, double hi,
                   double& out) {
  if (lo > hi) std::swap(lo, hi);
  if (std::fabs(hi - lo) < kEpsilon) {
    hi = lo + 1.0;
  }
  double f_lo = 0.0;
  double f_hi = 0.0;
  if (!evaluate_impl(model, lo, f_lo) || !evaluate_impl(model, hi, f_hi))
    return false;
  if (!std::isfinite(f_lo) || !std::isfinite(f_hi)) return false;

  if ((f_lo - y) * (f_hi - y) > 0) {
    double span = std::max(1.0, hi - lo);
    for (int i = 0; i < 6; ++i) {
      lo = std::max(0.0, lo - span);
      hi += span;
      if (!evaluate_impl(model, lo, f_lo) ||
          !evaluate_impl(model, hi, f_hi)) {
        return false;
      }
      if (!std::isfinite(f_lo) || !std::isfinite(f_hi)) return false;
      if ((f_lo - y) * (f_hi - y) <= 0) break;
      span *= 2.0;
    }
    if ((f_lo - y) * (f_hi - y) > 0) return false;
  }

  const bool increasing = f_hi >= f_lo;
  double left = lo;
  double right = hi;
  for (int iter = 0; iter < Limits::inverse_iterations; ++iter) {
    const double mid = 0.5 * (left + right);
    double f_mid = 0.0;
    if (!evaluate_impl(model, mid, f_mid)) return false;
    if (!std::isfinite(f_mid)) return false;
    const double diff = f_mid - y;
    if (std::fabs(diff) < 1e-6 || std::fabs(right - left) < 1e-6) {
      out = mid;
      return true;
    }
    if ((diff > 0) == increasing) {
      right = mid;
      f_hi = f_mid;
    } else {
      left = mid;
      f_lo = f_mid;
    }
  }
  out = 0.5 * (left + right);
  return true;
}

template <class Fn>
bool encode_segments(uint32_t field, const auto& segments, Fn fn) {
  ProtoOutput counter(nullptr, 0, true);
  for (std::size_t i = 0; i < segments.size; ++i) {
    if (!counter.write_message(field, [&](ProtoOutput& out) { return fn(out, segments[i]); }))
      return false;
  }
  return counter.ok;
}

bool encode_point(const SamplePoint& pt, ProtoOutput& out) {
  return out.write_key(1, 5) && out.write_fixed32(encode_float(pt.solubility)) &&
         out.write_key(2, 5) && out.write_fixed32(encode_float(pt.reactivity));
}

bool encode_multiline_segment(ProtoOutput& out, const MultiLineSegment& seg) {
  return out.write_key(1, 5) && out.write_fixed32(encode_float(seg.x0)) &&
         out.write_key(2, 5) && out.write_fixed32(encode_float(seg.k)) &&
         out.write_key(3, 5) && out.write_fixed32(encode_float(seg.b));
}

bool encode_spline_segment(ProtoOutput& out, const SplineSegment& seg) {
  return out.write_key(1, 5) && out.write_fixed32(encode_float(seg.x0)) &&
         out.write_key(2, 5) && out.write_fixed32(encode_float(seg.a)) &&
         out.write_key(3, 5) && out.write_fixed32(encode_float(seg.b)) &&
         out.write_key(4, 5) && out.write_fixed32(encode_float(seg.c)) &&
         out.write_key(5, 5) && out.write_fixed32(encode_float(seg.d));
}

bool encode_poly_coeffs(ProtoOutput& out, const ParamsPoly& poly) {
  if (!out.write_key(1, 0)) return false;
  if (!out.write_varint(poly.degree)) return false;
  if (!out.write_key(2, 2)) return false;
  const std::size_t count = poly.coeffs.size;
  if (!out.write_varint(count * sizeof(uint32_t))) return false;
  for (std::size_t i = 0; i < count; ++i) {
    if (!out.write_fixed32(encode_float(poly.coeffs[i]))) return false;
  }
  return true;
}

bool encode_params_variant(const FittingModel& model, ProtoOutput& out) {
  return std::visit(
      [&](auto&& param) -> bool {
        using T = std::decay_t<decltype(param)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
          return false;
        } else if constexpr (std::is_same_v<T, ParamsLinear>) {
          return out.write_message(4, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.k)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b));
          });
        } else if constexpr (std::is_same_v<T, ParamsLog>) {
          return out.write_message(5, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b));
          });
        } else if constexpr (std::is_same_v<T, ParamsExp>) {
          return out.write_message(6, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b));
          });
        } else if constexpr (std::is_same_v<T, ParamsPower>) {
          return out.write_message(7, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b));
          });
        } else if constexpr (std::is_same_v<T, ParamsHill>) {
          return out.write_message(8, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b)) &&
                   inner.write_key(3, 5) &&
                   inner.write_fixed32(encode_float(param.c));
          });
        } else if constexpr (std::is_same_v<T, ParamsLogist3P>) {
          return out.write_message(9, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b)) &&
                   inner.write_key(3, 5) &&
                   inner.write_fixed32(encode_float(param.c));
          });
        } else if constexpr (std::is_same_v<T, ParamsLogist4P>) {
          return out.write_message(10, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b)) &&
                   inner.write_key(3, 5) &&
                   inner.write_fixed32(encode_float(param.c)) &&
                   inner.write_key(4, 5) &&
                   inner.write_fixed32(encode_float(param.d));
          });
        } else if constexpr (std::is_same_v<T, ParamsLogist5P>) {
          return out.write_message(11, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.k)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(3, 5) &&
                   inner.write_fixed32(encode_float(param.b)) &&
                   inner.write_key(4, 5) &&
                   inner.write_fixed32(encode_float(param.c)) &&
                   inner.write_key(5, 5) &&
                   inner.write_fixed32(encode_float(param.r));
          });
        } else if constexpr (std::is_same_v<T, ParamsExp5P>) {
          return out.write_message(12, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b)) &&
                   inner.write_key(3, 5) &&
                   inner.write_fixed32(encode_float(param.c)) &&
                   inner.write_key(4, 5) &&
                   inner.write_fixed32(encode_float(param.d)) &&
                   inner.write_key(5, 5) &&
                   inner.write_fixed32(encode_float(param.e));
          });
        } else if constexpr (std::is_same_v<T, ParamsMMF>) {
          return out.write_message(13, [&](ProtoOutput& inner) {
            return inner.write_key(1, 5) &&
                   inner.write_fixed32(encode_float(param.a)) &&
                   inner.write_key(2, 5) &&
                   inner.write_fixed32(encode_float(param.b)) &&
                   inner.write_key(3, 5) &&
                   inner.write_fixed32(encode_float(param.c)) &&
                   inner.write_key(4, 5) &&
                   inner.write_fixed32(encode_float(param.d));
          });
        } else if constexpr (std::is_same_v<T, ParamsPoly>) {
          return out.write_message(14, [&](ProtoOutput& inner) {
            return encode_poly_coeffs(inner, param);
          });
        } else if constexpr (std::is_same_v<T, ParamsMultiLine>) {
          return out.write_message(15, [&](ProtoOutput& inner) {
            bool ok = true;
            for (std::size_t i = 0; i < param.segments.size && ok; ++i) {
              ok = inner.write_message(1, [&](ProtoOutput& segOut) {
                return encode_multiline_segment(segOut, param.segments[i]);
              });
            }
            return ok;
          });
        } else if constexpr (std::is_same_v<T, ParamsSplineCubic>) {
          return out.write_message(16, [&](ProtoOutput& inner) {
            bool ok = true;
            for (std::size_t i = 0; i < param.segments.size && ok; ++i) {
              ok = inner.write_message(1, [&](ProtoOutput& segOut) {
                return encode_spline_segment(segOut, param.segments[i]);
              });
            }
            return ok;
          });
        } else {
          return false;
        }
      },
      model.params);
}

bool encode_fitting_message(const FittingModel& model, ProtoOutput& out) {
  if (!out.write_key(1, 0) ||
      !out.write_varint(static_cast<uint64_t>(model.id))) {
    return false;
  }

  const int32_t method = static_cast<int32_t>(model.method_raw);
  if (!out.write_key(2, 0) ||
      !out.write_varint(static_cast<uint64_t>(static_cast<uint32_t>(method)))) {
    return false;
  }

  for (std::size_t i = 0; i < model.points.size; ++i) {
    if (!out.write_message(3, [&](ProtoOutput& inner) {
          return encode_point(model.points[i], inner);
        }))
      return false;
  }

  return encode_params_variant(model, out);
}

bool restore_algo(FittingModel& model) {
  const int method = model.method_raw;
  if (method >= static_cast<int>(FiitingAlgo::Linear) &&
      method <= static_cast<int>(FiitingAlgo::SplineCubic)) {
    model.algo = static_cast<FiitingAlgo>(method);
    return true;
  }
  // Use variant type as fallback
  model.algo = std::visit(
      [](auto&& param) -> FiitingAlgo {
        using T = std::decay_t<decltype(param)>;
        if constexpr (std::is_same_v<T, ParamsLinear>)
          return FiitingAlgo::Linear;
        else if constexpr (std::is_same_v<T, ParamsLog>)
          return FiitingAlgo::Log;
        else if constexpr (std::is_same_v<T, ParamsExp>)
          return FiitingAlgo::Exp;
        else if constexpr (std::is_same_v<T, ParamsPower>)
          return FiitingAlgo::Power;
        else if constexpr (std::is_same_v<T, ParamsHill>)
          return FiitingAlgo::Hill;
        else if constexpr (std::is_same_v<T, ParamsLogist3P>)
          return FiitingAlgo::Logist3P;
        else if constexpr (std::is_same_v<T, ParamsLogist4P>)
          return FiitingAlgo::Logist4P;
        else if constexpr (std::is_same_v<T, ParamsLogist5P>)
          return FiitingAlgo::Logist5P;
        else if constexpr (std::is_same_v<T, ParamsExp5P>)
          return FiitingAlgo::Exp5P;
        else if constexpr (std::is_same_v<T, ParamsMMF>)
          return FiitingAlgo::MMF;
        else if constexpr (std::is_same_v<T, ParamsPoly>)
          return FiitingAlgo::Poly;
        else if constexpr (std::is_same_v<T, ParamsMultiLine>)
          return FiitingAlgo::MultiLine;
        else if constexpr (std::is_same_v<T, ParamsSplineCubic>)
          return FiitingAlgo::SplineCubic;
        else
          return FiitingAlgo::Linear;
      },
      model.params);
  model.method_raw = static_cast<int>(model.algo);
  return true;
}

}  // namespace

bool parse_from_proto(FittingModel& model, const uint8_t* buf, std::size_t len) {
  if (buf == nullptr || len == 0 || len > Limits::max_proto_bytes) return false;
  model = FittingModel{};
  std::memcpy(model.encoded.data(), buf, len);
  model.encoded_size = len;

  ProtoReader reader(buf, len);
  bool has_params = false;
  while (!reader.eof()) {
    uint32_t field = 0;
    uint8_t wire = 0;
    if (!reader.read_key(field, wire)) return false;
    switch (field) {
      case 1: {
        uint64_t id = 0;
        if (!reader.read_varint(id)) return false;
        model.id = static_cast<uint32_t>(id);
        break;
      }
      case 2: {
        uint64_t method = 0;
        if (!reader.read_varint(method)) return false;
        model.method_raw = static_cast<int32_t>(static_cast<uint32_t>(method));
        break;
      }
      case 3: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        SamplePoint pt{};
        if (!parse_point(sub, pt)) return false;
        if (!model.points.push_back(pt)) return false;
        break;
      }
      case 4: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsLinear param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 5: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsLog param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 6: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsExp param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 7: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsPower param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 8: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsHill param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 9: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsLogist3P param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 10: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsLogist4P param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 11: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsLogist5P param;
        if (!parse_logist5p(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 12: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsExp5P param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 13: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsMMF param;
        if (!parse_simple_float_msg(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 14: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsPoly param;
        if (!parse_poly(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 15: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsMultiLine param;
        if (!parse_multiline(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      case 16: {
        if (wire != 2) return false;
        std::size_t sub_len = 0;
        const uint8_t* ptr = nullptr;
        if (!reader.read_length(sub_len, ptr)) return false;
        ProtoReader sub(ptr, sub_len);
        ParamsSplineCubic param;
        if (!parse_spline(sub, param)) return false;
        model.params = param;
        has_params = true;
        break;
      }
      default:
        if (!reader.skip_field(wire)) return false;
    }
  }

  if (!has_params) return false;
  if (!compute_stats(model)) return false;
  restore_algo(model);
  return true;
}

bool encode_to_proto(const FittingModel& model, std::uint8_t* buf, std::size_t cap,
                     std::size_t* out_len) {
  if (model.encoded_size > 0) {
    if (model.encoded_size > cap) return false;
    std::memcpy(buf, model.encoded.data(), model.encoded_size);
    if (out_len) *out_len = model.encoded_size;
    return true;
  }

  ProtoOutput counter(nullptr, 0, true);
  if (!encode_fitting_message(model, counter)) return false;

  ProtoOutput writer(buf, cap);
  if (!encode_fitting_message(model, writer) || !writer.ok) return false;
  if (out_len) *out_len = writer.size();
  return true;
}

bool forward(const FittingModel& model, double x, double& out) {
  return evaluate_impl(model, x, out);
}

bool inverse(const FittingModel& model, double y, double& out) {
  double lo = model.xmin;
  double hi = model.xmax;
  if (!bracket_from_points(model, y, lo, hi)) {
    if (lo == hi) {
      lo = std::max<double>(0.0, lo - 1.0);
      hi = hi + 1.0;
    }
  }
  return solve_inverse(model, y, lo, hi, out);
}

bool format_params(const FittingModel& model, char* out, std::size_t cap) {
  if (!out || cap == 0) return false;
  std::size_t pos = 0;
  auto append = [&](const char* fmt, auto... args) {
    if (pos >= cap) return false;
    int written = std::snprintf(out + pos, cap - pos, fmt, args...);
    if (written < 0) return false;
    std::size_t w = static_cast<std::size_t>(written);
    if (w >= cap - pos) {
      pos = cap;
      return false;
    }
    pos += w;
    return true;
  };

  bool ok = std::visit(
      [&](auto&& param) -> bool {
        using T = std::decay_t<decltype(param)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
          return append("uninitialised");
        } else if constexpr (std::is_same_v<T, ParamsLinear>) {
          return append("k=%.6g, b=%.6g", param.k, param.b);
        } else if constexpr (std::is_same_v<T, ParamsLog>) {
          return append("a=%.6g, b=%.6g", param.a, param.b);
        } else if constexpr (std::is_same_v<T, ParamsExp>) {
          return append("a=%.6g, b=%.6g", param.a, param.b);
        } else if constexpr (std::is_same_v<T, ParamsPower>) {
          return append("a=%.6g, b=%.6g", param.a, param.b);
        } else if constexpr (std::is_same_v<T, ParamsHill>) {
          return append("a=%.6g, b=%.6g, c=%.6g", param.a, param.b, param.c);
        } else if constexpr (std::is_same_v<T, ParamsLogist3P>) {
          return append("a=%.6g, b=%.6g, c=%.6g", param.a, param.b, param.c);
        } else if constexpr (std::is_same_v<T, ParamsLogist4P>) {
          return append("a=%.6g, b=%.6g, c=%.6g, d=%.6g", param.a, param.b,
                        param.c, param.d);
        } else if constexpr (std::is_same_v<T, ParamsLogist5P>) {
          return append("k=%.6g, a=%.6g, b=%.6g, c=%.6g, r=%.6g", param.k,
                        param.a, param.b, param.c, param.r);
        } else if constexpr (std::is_same_v<T, ParamsExp5P>) {
          return append("a=%.6g, b=%.6g, c=%.6g, d=%.6g, e=%.6g", param.a,
                        param.b, param.c, param.d, param.e);
        } else if constexpr (std::is_same_v<T, ParamsMMF>) {
          return append("a=%.6g, b=%.6g, c=%.6g, d=%.6g", param.a, param.b,
                        param.c, param.d);
        } else if constexpr (std::is_same_v<T, ParamsPoly>) {
          if (!append("deg=%u:", param.degree)) return false;
          for (std::size_t i = 0; i < param.coeffs.size; ++i) {
            if (!append(" a%zu=%.6g", i, param.coeffs[i])) return false;
          }
          return true;
        } else if constexpr (std::is_same_v<T, ParamsMultiLine>) {
          if (!append("segments=%zu", param.segments.size)) return false;
          for (std::size_t i = 0; i < param.segments.size; ++i) {
            const auto& seg = param.segments[i];
            if (!append(" |[%zu] x0=%.6g, k=%.6g, b=%.6g", i, seg.x0, seg.k,
                        seg.b))
              return false;
          }
          return true;
        } else if constexpr (std::is_same_v<T, ParamsSplineCubic>) {
          if (!append("segments=%zu", param.segments.size)) return false;
          for (std::size_t i = 0; i < param.segments.size; ++i) {
            const auto& seg = param.segments[i];
            if (!append(" |[%zu] x0=%.6g, a=%.6g, b=%.6g, c=%.6g, d=%.6g", i,
                        seg.x0, seg.a, seg.b, seg.c, seg.d))
              return false;
          }
          return true;
        }
      },
      model.params);

  if (ok) {
    out[std::min(pos, cap - 1)] = '\0';
  }
  return ok;
}

bool EmbeddedCalibModel::fit(const double* x, const double* y, std::size_t n) {
  if (!x || !y || n < 2) return false;
  switch (m_model.algo) {
    case FiitingAlgo::Linear:
      return limited_fit_linear(m_model, x, y, n);
    default:
      return false;
  }
}

double EmbeddedCalibModel::forward(double x) const {
  double out = NaN();
  double value = 0.0;
  if (embedded::forward(m_model, x, value)) {
    out = value;
  }
  return out;
}

double EmbeddedCalibModel::inverse(double y) const {
  double out = NaN();
  double value = 0.0;
  if (embedded::inverse(m_model, y, value)) {
    out = value;
  }
  return out;
}

bool EmbeddedCalibModel::serialize(uint8_t* buf, size_t cap,
                                   size_t* out_len) const {
  if (!buf) return false;
  return encode_to_proto(m_model, buf, cap, out_len);
}

bool EmbeddedCalibModel::deserialize(const uint8_t* buf, size_t len) {
  return parse_from_proto(m_model, buf, len);
}

bool EmbeddedCalibModel::to_chars(char* out, size_t cap) const {
  return format_params(m_model, out, cap);
}

bool EmbeddedCalibModel::limited_fit_linear(FittingModel& model, const double* x,
                                            const double* y, std::size_t n) {
  double sumx = 0.0;
  double sumy = 0.0;
  double sumxx = 0.0;
  double sumxy = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    sumx += x[i];
    sumy += y[i];
    sumxx += x[i] * x[i];
    sumxy += x[i] * y[i];
  }
  const double denom = n * sumxx - sumx * sumx;
  if (std::fabs(denom) < kEpsilon) return false;
  const double k = (n * sumxy - sumx * sumy) / denom;
  const double b = (sumy - k * sumx) / n;

  ParamsLinear params;
  params.k = static_cast<float>(k);
  params.b = static_cast<float>(b);

  model = FittingModel{};
  model.params = params;
  model.algo = FiitingAlgo::Linear;
  model.method_raw = static_cast<int>(FiitingAlgo::Linear);

  for (std::size_t i = 0; i < n && i < Limits::max_points; ++i) {
    SamplePoint pt;
    pt.solubility = static_cast<float>(x[i]);
    pt.reactivity = static_cast<float>(y[i]);
    model.points.push_back(pt);
  }
  compute_stats(model);
  model.encoded_size = 0;  // serialized bytes are stale
  return true;
}

}  // namespace calib::embedded

