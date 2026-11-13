#include "Piecewise.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace calibfit {
namespace solvers {

namespace {

// R is upper triangular, so only its 16*17/2 used doubles are stored.
constexpr std::size_t UpperSize = MaxDimension * (MaxDimension + 1) / 2;

inline std::size_t upper_index(std::size_t row, std::size_t col) {
  return row * (2 * MaxDimension - row + 1) / 2 + (col - row);
}

double positive_power(double x, unsigned degree) {
  if (x <= 0.0)
    return 0.0;
  if (degree == 1)
    return x;
  if (degree == 2)
    return x * x;
  return x * x * x;
}

double power_value(const PowerCoefficients &a, int degree, double x) {
  double y = a[std::size_t(degree)];
  for (int i = degree - 1; i >= 0; --i)
    y = y * x + a[std::size_t(i)];
  return y;
}

// All real roots of a polynomial of degree <= 3 on [lo,hi]. Isolate intervals
// using derivative roots so even tangencies are checked.
std::size_t polynomial_roots(const PowerCoefficients &a, int degree, double lo,
                             double hi, PowerCoefficients &roots) {
  if (degree <= 0)
    return 0;
  if (degree == 1) {
    if (a[1] == 0)
      return 0;
    const double r = -a[0] / a[1];
    if (r < lo || r > hi || !std::isfinite(r))
      return 0;
    roots[0] = r;
    return 1;
  }
  PowerCoefficients derivative{};
  for (int j = 1; j <= degree; ++j)
    derivative[std::size_t(j - 1)] = j * a[std::size_t(j)];
  PowerCoefficients turning{};
  const std::size_t num =
      polynomial_roots(derivative, degree - 1, lo, hi, turning);
  std::array<double, 8> boundaries{};
  boundaries[0] = lo;
  for (std::size_t j = 0; j < num; ++j)
    boundaries[j + 1] = turning[j];
  boundaries[num + 1] = hi;
  std::size_t found = 0;
  for (std::size_t j = 0; j <= num; ++j) {
    double left = boundaries[j], right = boundaries[j + 1];
    double yl = power_value(a, degree, left);
    const double yr = power_value(a, degree, right);
    double root = std::numeric_limits<double>::quiet_NaN();
    if (yl == 0.0) {
      root = left;
    } else if (yl * yr < 0) {
      for (int iter = 0; iter < 65; ++iter) {
        const double mid = (left + right) * 0.5;
        const double ym = power_value(a, degree, mid);
        if ((ym > 0) == (yl > 0)) {
          left = mid;
          yl = ym;
        } else {
          right = mid;
        }
      }
      root = (left + right) * 0.5;
    } else if (yr == 0.0) {
      root = right;
    }
    if (std::isfinite(root) &&
        (found == 0 ||
         std::abs(root - roots[found - 1]) > 1e-12 * (1 + std::abs(root))))
      roots[found++] = root;
  }
  return found;
}

bool same_direction(double lower, double upper, double &direction,
                    bool allowStationary) {
  if (!std::isfinite(lower) || !std::isfinite(upper))
    return false;
  double sign;
  if (allowStationary) {
    if (lower >= 0 && upper > 0)
      sign = 1.0;
    else if (upper <= 0 && lower < 0)
      sign = -1.0;
    else
      return false;
  } else {
    if (lower <= 0 && upper >= 0)
      return false;
    sign = lower > 0 ? 1.0 : -1.0;
  }
  if (direction && direction != sign)
    return false;
  direction = sign;
  return true;
}

} // namespace

bool prepare(const double *x, const double *y, std::size_t n,
             const double *cuts, std::size_t count, Data &d) {
  if (!x || !y || n < 3 || n > MaxPoint || count >= MaxSegment ||
      (count && !cuts))
    return false;
  std::array<std::pair<double, double>, MaxPoint> sorted{};
  for (std::size_t i = 0; i < n; ++i) {
    if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
      return false;
    sorted[i] = std::make_pair(x[i], y[i]);
  }
  std::sort(sorted.begin(), sorted.begin() + n);
  d.left = sorted[0].first;
  d.span = sorted[n - 1].first - d.left;
  if (!(d.span > 0.0) || !std::isfinite(d.span))
    return false;
  for (std::size_t i = 0; i < n; ++i) {
    if (i && !(sorted[i].first > sorted[i - 1].first))
      return false;
    d.x[i] = (sorted[i].first - d.left) / d.span;
    d.y[i] = sorted[i].second;
  }
  d.n = n;
  d.segments = count + 1;
  d.knots[0] = 0.0;
  d.knots[count + 1] = 1.0;
  for (std::size_t j = 0; j < count; ++j) {
    if (!std::isfinite(cuts[j]) ||
        !(cuts[j] > d.left && cuts[j] < d.left + d.span) ||
        (j && !(cuts[j] > cuts[j - 1])))
      return false;
    bool found = false;
    for (std::size_t i = 1; i + 1 < n; ++i)
      if (std::abs(sorted[i].first - cuts[j]) <=
          1e-10 * std::max(1.0, std::abs(cuts[j])))
        found = true;
    if (!found)
      return false;
    d.knots[j + 1] = (cuts[j] - d.left) / d.span;
  }
  return true;
}

bool least_squares_inplace(Design &q, const std::array<double, MaxPoint> &y,
                           std::size_t n, std::size_t dim,
                           std::array<double, MaxDimension> &coeff) {
  if (!dim || dim > n || n > MaxPoint)
    return false;
  std::array<double, UpperSize> r{};
  std::array<double, MaxDimension> norms{}, rhs{};
  std::array<std::size_t, MaxDimension> permutation{};
  for (std::size_t j = 0; j < dim; ++j) {
    permutation[j] = j;
    for (std::size_t i = 0; i < n; ++i)
      norms[j] += q[i][j] * q[i][j];
  }
  const double scale = *std::max_element(norms.begin(), norms.begin() + dim);
  if (!(scale > 0) || !std::isfinite(scale))
    return false;
  for (std::size_t k = 0; k < dim; ++k) {
    std::size_t best = k;
    for (std::size_t j = k + 1; j < dim; ++j)
      if (norms[j] > norms[best])
        best = j;
    if (best != k) {
      for (std::size_t i = 0; i < n; ++i)
        std::swap(q[i][k], q[i][best]);
      for (std::size_t i = 0; i < k; ++i)
        std::swap(r[upper_index(i, k)], r[upper_index(i, best)]);
      std::swap(norms[k], norms[best]);
      std::swap(permutation[k], permutation[best]);
    }
    double sq = 0.0;
    for (std::size_t i = 0; i < n; ++i)
      sq += q[i][k] * q[i][k];
    if (!(sq > scale * 1e-13) || !std::isfinite(sq))
      return false;
    r[upper_index(k, k)] = std::sqrt(sq);
    for (std::size_t i = 0; i < n; ++i)
      q[i][k] /= r[upper_index(k, k)];
    for (std::size_t i = 0; i < n; ++i)
      rhs[k] += q[i][k] * y[i];
    for (std::size_t j = k + 1; j < dim; ++j) {
      double dot = 0.0;
      for (std::size_t i = 0; i < n; ++i)
        dot += q[i][k] * q[i][j];
      for (std::size_t i = 0; i < n; ++i)
        q[i][j] -= dot * q[i][k];
      // One re-orthogonalization step helps when knots are close.
      double correction = 0.0;
      for (std::size_t i = 0; i < n; ++i)
        correction += q[i][k] * q[i][j];
      for (std::size_t i = 0; i < n; ++i)
        q[i][j] -= correction * q[i][k];
      r[upper_index(k, j)] = dot + correction;
      norms[j] = 0.0;
      for (std::size_t i = 0; i < n; ++i)
        norms[j] += q[i][j] * q[i][j];
    }
  }
  std::array<double, MaxDimension> temp{};
  for (std::size_t k = dim; k-- > 0;) {
    double v = rhs[k];
    for (std::size_t j = k + 1; j < dim; ++j)
      v -= r[upper_index(k, j)] * temp[j];
    temp[k] = v / r[upper_index(k, k)];
    if (!std::isfinite(temp[k]))
      return false;
  }
  coeff.fill(0.0);
  for (std::size_t j = 0; j < dim; ++j)
    coeff[permutation[j]] = temp[j];
  return true;
}

double natural_basis(const Data &d, std::size_t idx, double t,
                     unsigned derivative) {
  if (idx == 0)
    return derivative ? 0.0 : 1.0;
  if (idx == 1)
    return derivative == 0 ? t : (derivative == 1 ? 1.0 : 0.0);
  // K nodes, K-2 basis functions: D_j - D_(K-2), j=0..K-3.
  const std::size_t K = d.segments + 1;
  const std::size_t j = idx - 2;
  const auto D = [&](std::size_t k) -> double {
    const double knot = d.knots[k], end = d.knots[K - 1];
    const double den = end - knot;
    const double p = positive_power(t - knot, 3 - derivative);
    const double q = positive_power(t - end, 3 - derivative);
    const double scale =
        derivative == 0
            ? 1.0
            : (derivative == 1 ? 3.0 : (derivative == 2 ? 6.0 : 6.0));
    if (derivative == 3)
      return 6.0 * (t > knot ? 1.0 : 0.0) / den -
             6.0 * (t > end ? 1.0 : 0.0) / den;
    return scale * (p - q) / den;
  };
  return D(j) - D(K - 2);
}

double segment_polynomial(const Coefficients &c, double x) {
  if (c.segment_count == 0 || !std::isfinite(x))
    return std::numeric_limits<double>::quiet_NaN();
  const Segment &s = segment_at(c, x);
  const double dx = x - double(s.x0);
  double result = 0;
  for (int j = c.coeff_count - 1; j >= 0; --j)
    result = result * dx + double(s.coeffs[j]);
  return result;
}

bool monotone_power_polynomial(const PowerCoefficients &coeff, unsigned degree,
                               double width, double &direction,
                               bool allowStationary) {
  if (!(width > 0) || degree < 1 || degree > 5)
    return false;
  PowerCoefficients slope{};
  for (unsigned j = 1; j <= degree; ++j)
    slope[j - 1] = double(j) * coeff[j];
  PowerCoefficients curvature{};
  for (unsigned j = 1; j < degree; ++j)
    curvature[j - 1] = double(j) * slope[j];
  PowerCoefficients extrema{};
  const std::size_t n =
      degree > 2
          ? polynomial_roots(curvature, int(degree) - 2, 0.0, width, extrema)
          : 0;
  double lower = std::min(power_value(slope, int(degree) - 1, 0),
                          power_value(slope, int(degree) - 1, width));
  double upper = std::max(power_value(slope, int(degree) - 1, 0),
                          power_value(slope, int(degree) - 1, width));
  for (std::size_t i = 0; i < n; ++i) {
    const double v = power_value(slope, int(degree) - 1, extrema[i]);
    lower = std::min(lower, v);
    upper = std::max(upper, v);
  }
  return same_direction(lower, upper, direction, allowStationary);
}

bool monotone_polynomial(double b, double c, double d, double width,
                         double &direction, bool allowStationary) {
  if (!(width > 0.0))
    return false;
  const double slope0 = b, slope1 = b + 2 * c * width + 3 * d * width * width;
  double lower = std::min(slope0, slope1), upper = std::max(slope0, slope1);
  if (d != 0.0) {
    const double vertex = -c / (3 * d);
    if (vertex > 0 && vertex < width) {
      const double slope = b + 2 * c * vertex + 3 * d * vertex * vertex;
      lower = std::min(lower, slope);
      upper = std::max(upper, slope);
    }
  }
  return same_direction(lower, upper, direction, allowStationary);
}

// Validate the entire declared interval, including extrapolation beyond the
// outer knots. The shared Piecewise routines check derivative extrema exactly.
bool valid_segment_domain(const Coefficients &c, const Domain &domain) {
  if (!coefficients_valid(c) || !c.segment_count || !domain.valid())
    return false;
  const bool linear = c.coeff_count == 2 && c.degree == 0;
  const bool cubic = c.coeff_count == 4 && c.degree == 0;
  if (!linear && !cubic &&
      !(c.degree >= 2 && c.degree <= 5 && c.coeff_count == c.degree + 1))
    return false;
  if (domain.low == domain.high) {
    const Segment &segment = segment_at(c, domain.low);
    const double y =
        linear ? double(segment.coeffs[0]) * domain.low + segment.coeffs[1]
               : segment_polynomial(c, domain.low);
    return std::isfinite(y);
  }
  double direction = 0;
  for (int i = 0; i < c.segment_count; ++i) {
    const double left =
        i == 0 ? domain.low : std::max(domain.low, double(c.segments[i].x0));
    const double right =
        i + 1 == c.segment_count
            ? domain.high
            : std::min(domain.high, double(c.segments[i + 1].x0));
    const Segment &segment = c.segments[i];
    // Segment boundaries must describe one continuous calibration curve.
    // At the upper endpoint, forward() still selects the following segment.
    if (i && left == double(segment.x0) && left > domain.low &&
        left <= domain.high) {
      const Segment &previous = c.segments[i - 1];
      double before = 0, after = 0;
      if (linear) {
        before = previous.coeffs[0] * left + previous.coeffs[1];
        after = segment.coeffs[0] * left + segment.coeffs[1];
      } else {
        const unsigned degree = cubic ? 3 : c.degree;
        for (int power = int(degree); power >= 0; --power)
          before = before * (left - previous.x0) + previous.coeffs[power];
        after = segment.coeffs[0];
      }
      // A jump much smaller than the absolute response can still make a
      // calibration non-injective. This is common for global [k,b] stored as
      // float when x has a large offset and a very narrow span (e.g. calendar
      // dates). Bound the allowed jump by the concentration error it would
      // introduce under the smaller adjacent slope, not just response size.
      double tolerance =
          1e-4 * std::max(1.0, std::max(std::abs(before), std::abs(after)));
      if (linear) {
        const double span = domain.high - domain.low;
        const double smallestSlope =
            std::min(std::abs(double(previous.coeffs[0])),
                     std::abs(double(segment.coeffs[0])));
        if (std::isfinite(span) && std::isfinite(smallestSlope)) {
          const double inversionTolerance = 1e-5 * span * smallestSlope;
          if (std::isfinite(inversionTolerance))
            tolerance = std::min(tolerance, inversionTolerance);
        }
      }
      if (!std::isfinite(before) || !std::isfinite(after) ||
          std::abs(before - after) > tolerance)
        return false;
    }
    if (left >= right)
      continue;
    if (linear) {
      PowerCoefficients local{};
      local[0] = segment.coeffs[1] + segment.coeffs[0] * left;
      local[1] = segment.coeffs[0];
      if (!monotone_power_polynomial(local, 1, right - left, direction, true))
        return false;
    } else {
      const unsigned degree = cubic ? 3 : c.degree;
      PowerCoefficients shifted{};
      const double offset = left - segment.x0;
      for (unsigned power = 0; power <= degree; ++power)
        for (unsigned j = power; j <= degree; ++j)
          shifted[power] += segment.coeffs[j] * binomial(j, power) *
                            std::pow(offset, int(j - power));
      if (cubic) {
        if (!monotone_polynomial(shifted[1], shifted[2], shifted[3],
                                 right - left, direction, true))
          return false;
      } else if (!monotone_power_polynomial(shifted, degree, right - left,
                                            direction, true))
        return false;
    }
  }
  return direction != 0;
}

} // namespace solvers
} // namespace calibfit
