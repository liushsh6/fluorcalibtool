#pragma once

#include <cfloat>
#include <cstdint>
#include <cstring>
#include <limits>

namespace fluor_peak {
namespace detail {

static_assert(sizeof(float) == 4 && sizeof(double) == 8 &&
                  std::numeric_limits<float>::is_iec559 &&
                  std::numeric_limits<double>::is_iec559,
              "CalcPeak requires IEEE binary32 and binary64 stores");

// The original x87 control word 0x037f rounds each instruction to 64
// significand bits, nearest/even. Windows can set the x87 precision control
// to 53 bits even when a compiler exposes an 80-bit long double. Use the
// software path there and on architectures with double or quad long double.
#if LDBL_MANT_DIG == 64 && !defined(_WIN32) &&                                 \
    (defined(__i386__) || defined(__x86_64__)) &&                              \
    !defined(FLUOR_PEAK_FORCE_SOFT_FLOAT)
using VendorFloat = long double;
inline float f32(VendorFloat x) {
  volatile float stored = static_cast<float>(x);
  return stored;
}
inline double f64(VendorFloat x) {
  volatile double stored = static_cast<double>(x);
  return stored;
}
#else

// Values are sign * (significand / 2^63) * 2^exponent. Scan indices and ADC
// values enter via binary64, where every supported integer is exact. The
// exponent range of finite intermediates in CalcPeak fits an int comfortably.
class VendorFloat {
  static const uint64_t top = uint64_t(1) << 63;
  static const int special = 32767;
  bool negative;
  int exponent;
  uint64_t significand;

  VendorFloat(bool sign, int exp, uint64_t mantissa)
      : negative(sign), exponent(exp), significand(mantissa) {}

  struct Pair {
    uint64_t high, low;
  };

  // Exact 64 x 64 product in base 2^32. Each partial sum fits a limb.
  static Pair product(uint64_t a, uint64_t b) {
    const uint64_t al = uint32_t(a), ah = a >> 32;
    const uint64_t bl = uint32_t(b), bh = b >> 32;
    const uint64_t lo = al * bl;
    const uint64_t mid1 = ah * bl + (lo >> 32);
    const uint64_t mid2 = al * bh + uint32_t(mid1);
    return {ah * bh + (mid1 >> 32) + (mid2 >> 32), (mid2 << 32) | uint32_t(lo)};
  }

  static VendorFloat increment(bool sign, int exp, uint64_t mantissa, bool up) {
    if (up) {
      ++mantissa;
      if (mantissa == 0)
        return VendorFloat(sign, exp + 1, top);
    }
    return VendorFloat(sign, exp, mantissa);
  }

  // Normalize two limbs before discarding the lower limb at the x87
  // instruction boundary. Exact cancellation rounds to positive zero.
  static VendorFloat rounded(bool sign, int exp, Pair p) {
    if (!p.high) {
      if (!p.low)
        return VendorFloat(false, 0, 0);
      p.high = p.low;
      p.low = 0;
      exp -= 64;
    }
    while (!(p.high & top)) {
      p.high = (p.high << 1) | (p.low >> 63);
      p.low <<= 1;
      --exp;
    }
    return increment(sign, exp, p.high,
                     p.low > top || (p.low == top && (p.high & 1)));
  }

  static uint64_t roundRight(uint64_t value, int shift) {
    if (shift >= 64)
      return shift == 64 && value > top ? 1 : 0;
    const uint64_t halfway = uint64_t(1) << (shift - 1);
    const uint64_t tail = value & ((halfway - 1) | halfway);
    const uint64_t kept = value >> shift;
    return kept + (tail > halfway || (tail == halfway && (kept & 1)));
  }

  // Encode directly at the requested precision to avoid double rounding
  // on an x87 -> binary32 store. The carry may reach the exponent field.
  uint64_t encode(int fractionBits, int exponentBits, int bias) const {
    const uint64_t sign = uint64_t(negative) << (fractionBits + exponentBits);
    const uint64_t unit = uint64_t(1) << fractionBits;
    const uint64_t infinity = ((uint64_t(1) << exponentBits) - 1) * unit;
    if (exponent == special)
      return sign | infinity | (significand ? unit / 2 : 0);
    if (!significand)
      return sign;
    if (exponent > bias)
      return sign | infinity;
    const int field = exponent + bias;
    const int shift = 63 - fractionBits;
    if (field <= 0)
      return sign | roundRight(significand, shift + 1 - field);
    return sign | (uint64_t(field - 1) * unit + roundRight(significand, shift));
  }

  // With remainder < denominator, compute one quotient bit and update
  // the remainder without overflowing a uint64_t on the doubling step.
  static bool divideBit(uint64_t &remainder, uint64_t denominator) {
    const uint64_t gap = denominator - remainder;
    if (remainder >= gap) {
      remainder -= gap;
      return true;
    }
    remainder += remainder;
    return false;
  }

public:
  VendorFloat(double value) {
    uint64_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    negative = (bits >> 63) != 0;
    const int field = int((bits >> 52) & 0x7ff);
    significand = (bits & ((uint64_t(1) << 52) - 1)) << 11;
    exponent = field - 1023;
    if (field == 0x7ff)
      exponent = special;
    else if (field != 0)
      significand |= top;
    else if (significand) {
      exponent = -1022;
      while (!(significand & top)) {
        significand <<= 1;
        --exponent;
      }
    }
  }

  friend float f32(VendorFloat x) {
    const uint32_t bits = uint32_t(x.encode(23, 8, 127));
    float result;
    std::memcpy(&result, &bits, sizeof result);
    return result;
  }

  friend double f64(VendorFloat x) {
    const uint64_t bits = x.encode(52, 11, 1023);
    double result;
    std::memcpy(&result, &bits, sizeof result);
    return result;
  }

  friend VendorFloat operator+(VendorFloat a, VendorFloat b) {
    if (a.exponent == special || b.exponent == special)
      return f64(a) + f64(b);
    if (!a.significand && !b.significand)
      return VendorFloat(a.negative && b.negative, 0, 0);
    if (!a.significand)
      return b;
    if (!b.significand)
      return a;
    if (a.exponent < b.exponent ||
        (a.exponent == b.exponent && a.significand < b.significand))
      return b + a;
    const int distance = a.exponent - b.exponent;
    // Just below a power of two, the nearest smaller value is half
    // as far away as the nearest larger one. Retain distance 65 too.
    if (distance > 65)
      return a;
    uint64_t high = b.significand, low = 0;
    if (distance >= 64) {
      high = 0;
      low = distance == 64 ? b.significand
                           : ((b.significand >> 1) | (b.significand & 1));
    } else if (distance) {
      high >>= distance;
      low = b.significand << (64 - distance);
    }
    if (a.negative != b.negative)
      return rounded(a.negative, a.exponent,
                     {a.significand - high - (low != 0), uint64_t(0) - low});
    high += a.significand;
    if (high < a.significand) {
      low = (high << 63) | (low >> 1) | (low & 1);
      high = top | (high >> 1);
      ++a.exponent;
    }
    return rounded(a.negative, a.exponent, {high, low});
  }

  friend VendorFloat operator-(VendorFloat a, VendorFloat b) {
    b.negative = !b.negative;
    return a + b;
  }

  friend VendorFloat operator*(VendorFloat a, VendorFloat b) {
    if (a.exponent == special || b.exponent == special)
      return f64(a) * f64(b);
    const bool sign = a.negative != b.negative;
    if (!a.significand || !b.significand)
      return VendorFloat(sign, 0, 0);
    return rounded(sign, a.exponent + b.exponent + 1,
                   product(a.significand, b.significand));
  }

  friend VendorFloat operator/(VendorFloat a, VendorFloat b) {
    if (a.exponent == special || b.exponent == special || !b.significand)
      return f64(a) / f64(b);
    const bool sign = a.negative != b.negative;
    if (!a.significand)
      return VendorFloat(sign, 0, 0);
    int exp = a.exponent - b.exponent;
    uint64_t remainder = a.significand;
    if (remainder < b.significand) {
      divideBit(remainder, b.significand);
      --exp;
    } else
      remainder -= b.significand;
    uint64_t quotient = 1;
    for (int i = 0; i < 63; ++i)
      quotient = (quotient << 1) | divideBit(remainder, b.significand);
    const uint64_t gap = b.significand - remainder;
    return increment(sign, exp, quotient,
                     remainder > gap || (remainder == gap && (quotient & 1)));
  }
};

// Make friend-defined stores available both to ADL and qualified lookup.
inline float f32(VendorFloat x);
inline double f64(VendorFloat x);

#endif

} // namespace detail
} // namespace fluor_peak
