#pragma once
// Fixed-double storage with 64-bit-significand intermediate expressions.
// TwoSum/FMA residuals preserve the original x87 polynomial SVD's expression
// precision even when ARM long double is the same type as double. This is not
// an emulator for the x87 extended exponent range. Callers reject nonfinite
// power matrices and results. Requires ordinary round-to-nearest arithmetic.
#include <cmath>
#include <limits>
namespace calibfit {
namespace solvers {
namespace elisa_polynomial_precision {
struct Wide {
  double hi, lo;
  Wide() : hi(0), lo(0) {}
  Wide(double value) : hi(value), lo(0) {}
  static Wide parts(double high, double low) {
    Wide r;
    r.hi = high;
    r.lo = low;
    return r;
  }
  explicit operator double() const { return hi + lo; }
};
inline Wide normalize(double hi, double lo) {
  const double sum = hi + lo;
  const double tail = lo - (sum - hi);
  return Wide::parts(sum, tail);
}
inline Wide add_full(Wide a, Wide b) {
  const double sum = a.hi + b.hi;
  if (!std::isfinite(sum))
    return Wide(sum);
  const double v = sum - a.hi;
  const double error = (a.hi - (sum - v)) + (b.hi - v);
  return normalize(sum, error + a.lo + b.lo);
}
inline Wide negate(Wide a) { return Wide::parts(-a.hi, -a.lo); }
inline Wide multiply_full(Wide a, Wide b) {
  const double product = a.hi * b.hi;
  if (!std::isfinite(product))
    return Wide(product);
  const double error =
      std::fma(a.hi, b.hi, -product) + a.hi * b.lo + a.lo * b.hi + a.lo * b.lo;
  return normalize(product, error);
}
inline Wide rounded(Wide a) {
  if (a.hi == 0 || !std::isfinite(a.hi))
    return a;
  int exponent = 0;
  const double fraction = std::frexp(a.hi, &exponent);
  // If the high double is exactly a power of two and its tail points toward
  // zero, the complete value belongs to the lower binade (one extra bit).
  if (std::fabs(fraction) == .5 && a.lo != 0 &&
      std::signbit(a.hi) != std::signbit(a.lo))
    --exponent;
  const double quantum = std::ldexp(1., exponent - 64);
  if (quantum == 0 || !std::isfinite(quantum))
    return a;
  // The high word is a multiple of 2048 quanta. Rounding the low word to an
  // even integer therefore also rounds the complete 64-bit significand even.
  return normalize(a.hi, std::nearbyint(a.lo / quantum) * quantum);
}
inline Wide operator+(Wide a, Wide b) { return rounded(add_full(a, b)); }
inline Wide operator-(Wide a, Wide b) {
  return rounded(add_full(a, negate(b)));
}
inline Wide operator-(Wide a) { return negate(a); }
inline Wide operator*(Wide a, Wide b) { return rounded(multiply_full(a, b)); }
inline Wide operator/(Wide a, Wide b) {
  const double q1 = a.hi / b.hi;
  if (!std::isfinite(q1))
    return Wide(q1);
  const Wide residual = add_full(a, negate(multiply_full(b, Wide(q1))));
  const double q2 = (residual.hi + residual.lo) / b.hi;
  return rounded(add_full(Wide(q1), Wide(q2)));
}
inline bool operator==(Wide a, Wide b) { return a.hi == b.hi && a.lo == b.lo; }
inline bool operator!=(Wide a, Wide b) { return !(a == b); }
inline bool operator<(Wide a, Wide b) {
  return a.hi < b.hi || (a.hi == b.hi && a.lo < b.lo);
}
inline bool operator>(Wide a, Wide b) { return b < a; }
inline bool operator<=(Wide a, Wide b) { return a < b || a == b; }
inline bool operator>=(Wide a, Wide b) { return b <= a; }
inline Wide sqrt(Wide a) {
  const double q1 = std::sqrt(a.hi);
  if (q1 == 0 || !std::isfinite(q1))
    return Wide(q1);
  const Wide residual = add_full(a, negate(multiply_full(Wide(q1), Wide(q1))));
  const double q2 = (residual.hi + residual.lo) / (2 * q1);
  return rounded(add_full(Wide(q1), Wide(q2)));
}
inline Wide fabs(Wide a) { return a < Wide(0) ? -a : a; }
inline Wide max(Wide a, Wide b) { return a < b ? b : a; }
inline bool isfinite(Wide a) {
  return std::isfinite(a.hi) && std::isfinite(a.lo);
}
struct StoredDouble {
  double value;
  StoredDouble() : value(0) {}
  StoredDouble(double a) : value(a) {}
  StoredDouble(Wide a) : value(static_cast<double>(a)) {}
  operator Wide() const { return Wide(value); }
  explicit operator double() const { return value; }
  StoredDouble &operator=(double a) {
    value = a;
    return *this;
  }
  StoredDouble &operator=(Wide a) {
    value = static_cast<double>(a);
    return *this;
  }
  StoredDouble &operator+=(Wide a) { return *this = Wide(value) + a; }
  StoredDouble &operator-=(Wide a) { return *this = Wide(value) - a; }
  StoredDouble &operator*=(Wide a) { return *this = Wide(value) * a; }
  StoredDouble &operator/=(Wide a) { return *this = Wide(value) / a; }
};
using D = StoredDouble;
} // namespace elisa_polynomial_precision
} // namespace solvers
} // namespace calibfit
