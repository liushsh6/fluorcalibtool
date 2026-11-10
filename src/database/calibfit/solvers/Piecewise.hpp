#pragma once

#include <array>
#include <cstddef>

#include "../core/Coefficients.hpp"
#include "../core/Domain.hpp"

namespace calibfit {
namespace solvers {

constexpr std::size_t MaxPoint = Limits::max_points;
constexpr std::size_t MaxDimension = Limits::max_points;
constexpr std::size_t MaxSegment = Limits::max_spline_segments;

typedef std::array<std::array<double, MaxDimension>, MaxPoint> Design;
typedef std::array<double, 6> PowerCoefficients;

struct Data {
  std::array<double, MaxPoint> x{}, y{};
  double left = 0.0, span = 1.0;
  std::size_t n = 0, segments = 0;
  std::array<double, MaxSegment + 1> knots{}; // normalized [0,1]
};

// Rejects duplicate concentrations and unsorted breakpoints, then normalizes
// the samples to [0,1]. Every sample stays in the regression.
bool prepare(const double *x, const double *y, std::size_t n,
             const double *cuts, std::size_t count, Data &d);

// Pivoted modified Gram-Schmidt QR, avoiding normal-equation conditioning.
// The design matrix is overwritten so no second 16x16 buffer is needed.
bool least_squares_inplace(Design &q, const std::array<double, MaxPoint> &y,
                           std::size_t n, std::size_t dim,
                           std::array<double, MaxDimension> &coeff);

// Normalized natural-cubic truncated power spline basis.
double natural_basis(const Data &d, std::size_t idx, double t,
                     unsigned derivative = 0);

// Evaluates the segment containing x as a polynomial in (x - x0), with
// coefficients in ascending powers. Shared by Spline and Poly.
double segment_polynomial(const Coefficients &c, double x);

// Binomial coefficient for the supported polynomial degrees (<= 5).
inline double binomial(std::size_t n, std::size_t k) {
  double v = 1;
  for (std::size_t i = 1; i <= k; ++i)
    v = v * double(n - i + 1) / double(i);
  return v;
}

// Checks exact derivative extrema on [0,width]. A zero derivative is rejected
// conservatively unless allowStationary is set. `direction` carries the slope
// sign between segments; an isolated zero slope can still be uniquely inverted.
bool monotone_power_polynomial(const PowerCoefficients &coeff, unsigned degree,
                               double width, double &direction,
                               bool allowStationary = false);
bool monotone_polynomial(double b, double c, double d, double width,
                         double &direction, bool allowStationary = false);

// Checks continuity and derivative extrema on the entire requested interval,
// including extrapolation beyond the outer knots. For MultiLine, coeffs are
// global [slope,intercept]; other segments use powers of (x-x0).
bool valid_segment_domain(const Coefficients &c, const Domain &domain);

} // namespace solvers
} // namespace calibfit
