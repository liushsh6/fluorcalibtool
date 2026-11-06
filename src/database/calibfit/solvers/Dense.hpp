#pragma once

#include <algorithm>
#include <cmath>

namespace calibfit {
namespace solvers {

// Gauss-Jordan elimination with partial pivoting, for the small damped normal
// equations of the Hill and MMF iterations.
template <int N>
inline bool gauss_jordan(const double (&matrix)[N][N], const double (&rhs)[N],
                         double (&solution)[N]) {
  double A[N][N];
  double b[N];
  for (int r = 0; r < N; ++r) {
    for (int c = 0; c < N; ++c)
      A[r][c] = matrix[r][c];
    b[r] = rhs[r];
  }
  for (int i = 0; i < N; ++i) {
    int pivot = i;
    double largest = std::fabs(A[i][i]);
    for (int r = i + 1; r < N; ++r) {
      const double value = std::fabs(A[r][i]);
      if (value > largest) {
        largest = value;
        pivot = r;
      }
    }
    if (largest < 1e-18)
      return false;
    if (pivot != i) {
      for (int c = i; c < N; ++c)
        std::swap(A[i][c], A[pivot][c]);
      std::swap(b[i], b[pivot]);
    }
    const double inverse = 1.0 / A[i][i];
    for (int c = i; c < N; ++c)
      A[i][c] *= inverse;
    b[i] *= inverse;
    for (int r = 0; r < N; ++r) {
      if (r == i)
        continue;
      const double factor = A[r][i];
      if (factor == 0.0)
        continue;
      for (int c = i; c < N; ++c)
        A[r][c] -= factor * A[i][c];
      b[r] -= factor * b[i];
    }
  }
  for (int i = 0; i < N; ++i)
    solution[i] = b[i];
  return true;
}

// Dense row-major matrix helpers for the Exp5P normal equations.

// result = transpose(source), where source is rows x columns.
void transpose(double *result, const double *source, int rows, int columns);

// result = left * right: left is rows x inner, right is inner x columns.
void multiply(double *result, const double *left, const double *right, int rows,
              int columns, int inner);

// 4x4 inverse through an unpivoted LU factorization. `matrix` is overwritten.
bool invert4(double *result, double *matrix);

} // namespace solvers
} // namespace calibfit
