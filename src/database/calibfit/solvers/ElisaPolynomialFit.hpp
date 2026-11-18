#pragma once
// SPDX-License-Identifier: LGPL-2.0-only
// Adapted from DMath Matrices.pas / Regress.pas, (c) Jean Debord, 2000-2001.
// Modified 2026-11-17: fixed 16x6 C++11 storage, bounded iterations, explicit
// finite-input checks, and portable expression precision for EXE compatibility.
// Source/version, attribution and license: third_party/licenses/DMath-NOTICE.md
// GNU Library GPL v2; no warranty. See DMath-LGPL-2.0.txt and DMath-GPL-2.0.txt.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include "../core/Limits.hpp"
#include "ElisaFloatExpr.hpp"
// Keep phase/expression temporaries out of the caller's frame. The ARM -Os
// compiler otherwise reserves all aggregate expression slots in one SVD frame.
// Splitting only at existing stored-double assignment boundaries preserves the
// numerical operation order while bounding the complete nested stack chain.
#if defined(__GNUC__) || defined(__clang__)
#define CALIBFIT_ELISA_SVD_NOINLINE __attribute__((noinline))
#elif defined(_MSC_VER)
#define CALIBFIT_ELISA_SVD_NOINLINE __declspec(noinline)
#else
#define CALIBFIT_ELISA_SVD_NOINLINE
#endif
namespace calibfit {
namespace solvers {
namespace elisa_polynomial_detail {
using elisa_polynomial_precision::D;
using elisa_polynomial_precision::Wide;
inline Wide fab(Wide v) { return elisa_polynomial_precision::fabs(v); }
inline Wide sqrt0(Wide v) { return elisa_polynomial_precision::sqrt(v); }
inline Wide max0(Wide a, Wide b) {
  return elisa_polynomial_precision::max(a, b);
}
inline D hypot0(D x, D y) {
  x = fab(x);
  y = fab(y);
  if (x > y)
    return x * sqrt0(1 + (y / x) * (y / x));
  return y == 0 ? 0 : y * sqrt0(1 + (x / y) * (x / y));
}
inline D sg(D f) { return f >= 0 ? 1 : -1; }
CALIBFIT_ELISA_SVD_NOINLINE inline void
reduce_bidiagonal(D a[16][6], int rows, int cols, D s[6], D r[6], D &anorm) {
  int i, j, k, l;
  D f = 0, g = 0, h = 0, sum = 0, scale = 0;
  for (i = 0; i < cols; ++i) {
    l = i + 1;
    r[i] = scale * g;
    g = 0;
    sum = 0;
    scale = 0;
    if (i < rows) {
      for (k = i; k < rows; ++k)
        scale += fab(a[k][i]);
      if (scale != 0) {
        for (k = i; k < rows; ++k) {
          a[k][i] /= scale;
          sum += a[k][i] * a[k][i];
        }
        f = a[i][i];
        g = -sg(f) * sqrt0(sum);
        h = f * g - sum;
        a[i][i] = f - g;
        if (i != cols - 1) {
          for (j = l; j < cols; ++j) {
            sum = 0;
            for (k = i; k < rows; ++k)
              sum += a[k][i] * a[k][j];
            f = sum / h;
            for (k = i; k < rows; ++k)
              a[k][j] += f * a[k][i];
          }
        }
        for (k = i; k < rows; ++k)
          a[k][i] = scale * a[k][i];
      }
    }
    s[i] = scale * g;
    g = 0;
    sum = 0;
    scale = 0;
    if (i < rows && i != cols - 1) {
      for (k = l; k < cols; ++k)
        scale += fab(a[i][k]);
      if (scale != 0) {
        for (k = l; k < cols; ++k) {
          a[i][k] /= scale;
          sum += a[i][k] * a[i][k];
        }
        f = a[i][l];
        g = -sg(f) * sqrt0(sum);
        h = f * g - sum;
        a[i][l] = f - g;
        for (k = l; k < cols; ++k)
          r[k] = a[i][k] / h;
        if (i != rows - 1)
          for (j = l; j < rows; ++j) {
            sum = 0;
            for (k = l; k < cols; ++k)
              sum += a[j][k] * a[i][k];
            for (k = l; k < cols; ++k)
              a[j][k] += sum * r[k];
          }
        for (k = l; k < cols; ++k)
          a[i][k] = scale * a[i][k];
      }
    }
    anorm = max0(anorm, fab(s[i]) + fab(r[i]));
  }
}
CALIBFIT_ELISA_SVD_NOINLINE inline void
accumulate_right(D a[16][6], int cols, const D r[6], D v[6][6]) {
  int i, j, k, l = 0;
  D g = 0, sum = 0;
  for (i = cols - 1; i >= 0; --i) {
    if (i < cols - 1) {
      if (g != 0) {
        for (j = l; j < cols; ++j)
          v[j][i] = (a[i][j] / a[i][l]) / g;
        for (j = l; j < cols; ++j) {
          sum = 0;
          for (k = l; k < cols; ++k)
            sum += a[i][k] * v[k][j];
          for (k = l; k < cols; ++k)
            v[k][j] += sum * v[k][i];
        }
      }
      for (j = l; j < cols; ++j) {
        v[i][j] = 0;
        v[j][i] = 0;
      }
    }
    v[i][i] = 1;
    g = r[i];
    l = i;
  }
}
CALIBFIT_ELISA_SVD_NOINLINE inline void
accumulate_left(D a[16][6], int rows, int cols, const D s[6]) {
  int i, j, k, l;
  D f = 0, g = 0, sum = 0;
  for (i = cols - 1; i >= 0; --i) {
    l = i + 1;
    g = s[i];
    if (i < cols - 1)
      for (j = l; j < cols; ++j)
        a[i][j] = 0;
    if (g != 0) {
      g = 1 / g;
      if (i != cols - 1)
        for (j = l; j < cols; ++j) {
          sum = 0;
          for (k = l; k < rows; ++k)
            sum += a[k][i] * a[k][j];
          f = (sum / a[i][i]) * g;
          for (k = i; k < rows; ++k)
            a[k][j] += f * a[k][i];
        }
      for (j = i; j < rows; ++j)
        a[j][i] *= g;
    } else
      for (j = i; j < rows; ++j)
        a[j][i] = 0;
    a[i][i] += 1;
  }
}
CALIBFIT_ELISA_SVD_NOINLINE inline void
rotate_columns(D a[][6], int rows, int first, int second, D c, D t) {
  for (int j = 0; j < rows; ++j) {
    const D y = a[j][first], z = a[j][second];
    a[j][first] = y * c + z * t;
    a[j][second] = -y * t + z * c;
  }
}
CALIBFIT_ELISA_SVD_NOINLINE inline D initial_shift(D y, D z, D g, D h) {
  return ((y - z) * (y + z) + (g - h) * (g + h)) / (2 * h * y);
}
CALIBFIT_ELISA_SVD_NOINLINE inline D finish_shift(D x, D y, D z, D h, D f,
                                                  D g) {
  return ((x - z) * (x + z) + h * ((y / (f + sg(f) * fab(g))) - h)) / x;
}
CALIBFIT_ELISA_SVD_NOINLINE inline D qr_shift(D x, D y, D z, D g, D h) {
  const D f = initial_shift(y, z, g, h);
  g = hypot0(f, 1);
  return finish_shift(x, y, z, h, f, g);
}
CALIBFIT_ELISA_SVD_NOINLINE inline bool diagonalize(D a[16][6], int rows,
                                                    int cols, D s[6], D v[6][6],
                                                    D r[6], D anorm) {
  int i, j, k, l = 0, n = 0, its;
  D c = 0, f = 0, g = 0, h = 0, t = 0, x = 0, y = 0, z = 0;
  for (k = cols - 1; k >= 0; --k) {
    for (its = 1; its <= 30; ++its) {
      for (l = k; l >= 0; --l) {
        n = l - 1;
        if (fab(r[l]) + anorm == anorm)
          goto two;
        if (n < 0)
          return false;
        if (fab(s[n]) + anorm == anorm)
          goto one;
      }
    one:
      t = 1;
      for (i = l; i <= k; ++i) {
        f = t * r[i];
        if (fab(f) + anorm != anorm) {
          g = s[i];
          h = hypot0(f, g);
          s[i] = h;
          h = 1 / h;
          c = g * h;
          t = -(f * h);
          rotate_columns(a, rows, n, i, c, t);
        }
      }
    two:
      z = s[k];
      if (l == k) {
        if (z < 0) {
          s[k] = -z;
          for (j = 0; j < cols; ++j)
            v[j][k] = -v[j][k];
        }
        goto three;
      }
      if (its == 30)
        return false;
      x = s[l];
      n = k - 1;
      y = s[n];
      g = r[n];
      h = r[k];
      f = qr_shift(x, y, z, g, h);
      c = 1;
      t = 1;
      for (j = l; j <= n; ++j) {
        i = j + 1;
        g = r[i];
        y = s[i];
        h = t * g;
        g = c * g;
        z = hypot0(f, h);
        r[j] = z;
        c = f / z;
        t = h / z;
        f = x * c + g * t;
        g = -x * t + g * c;
        h = y * t;
        y = y * c;
        rotate_columns(v, cols, j, i, c, t);
        z = hypot0(f, h);
        s[j] = z;
        if (z != 0) {
          z = 1 / z;
          c = f * z;
          t = h * z;
        }
        f = c * g + t * y;
        x = -t * g + c * y;
        rotate_columns(a, rows, j, i, c, t);
      }
      r[l] = 0;
      r[k] = f;
      s[k] = x;
    }
  three:;
  }
  return true;
}
inline bool svd(D a[16][6], int rows, int cols, D s[6], D v[6][6]) {
  D anorm = 0, r[6] = {};
  reduce_bidiagonal(a, rows, cols, s, r, anorm);
  accumulate_right(a, cols, r, v);
  accumulate_left(a, rows, cols, s);
  return diagonalize(a, rows, cols, s, v, r, anorm);
}

} // namespace elisa_polynomial_detail
// Original unweighted polynomial path: raw x powers, SVD, and singular-value
// truncation below n*double_epsilon*max(s). Normalize neither x nor columns:
// that would retain directions deliberately discarded by the original path.
inline bool elisa_polynomial_fit(const double *x, const double *y,
                                 std::size_t n, unsigned degree,
                                 double coefficients[6]) {
  using namespace elisa_polynomial_detail;
  if (!x || !y || !coefficients || n < degree + 1 || n > Limits::max_points ||
      degree < 2 || degree > 5)
    return false;
  D a[16][6] = {}, v[6][6] = {}, singular[6] = {}, tmp[6] = {};
  for (std::size_t i = 0; i < n; ++i) {
    if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
      return false;
    a[i][0] = 1;
    for (unsigned j = 1; j <= degree; ++j) {
      a[i][j] = a[i][j - 1] * D(x[i]);
      if (!std::isfinite(static_cast<double>(a[i][j])))
        return false;
    }
  }
  if (!svd(a, int(n), int(degree + 1), singular, v))
    return false;
  D threshold = double(n) * std::numeric_limits<double>::epsilon() *
                (*std::max_element(singular, singular + degree + 1));
  if (!std::isfinite(static_cast<double>(threshold)))
    return false;
  for (unsigned j = 0; j <= degree; ++j) {
    if (!std::isfinite(static_cast<double>(singular[j])))
      return false;
    if (singular[j] > 0 && singular[j] >= threshold) {
      for (std::size_t i = 0; i < n; ++i)
        tmp[j] += a[i][j] * D(y[i]);
      tmp[j] /= singular[j];
    }
  }
  for (unsigned j = 0; j <= degree; ++j) {
    D sum = 0;
    for (unsigned k = 0; k <= degree; ++k)
      sum += v[j][k] * tmp[k];
    coefficients[j] = static_cast<double>(sum);
    if (!std::isfinite(coefficients[j]))
      return false;
  }
  return true;
}
} // namespace solvers
} // namespace calibfit

#undef CALIBFIT_ELISA_SVD_NOINLINE
