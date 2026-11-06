#include "Dense.hpp"

#include <cfloat>
#include <cmath>

namespace calibfit {
namespace solvers {

namespace {

constexpr int N = 4;

// In-place Doolittle factorization, split into unit-lower and upper factors.
void lu_factor(double *lower, double *upper, double *s) {
  for (int i = 1; i < N; ++i)
    s[i * N] = s[i * N] / s[0];

  for (int k = 1; k < N; ++k) {
    for (int j = k; j < N; ++j) {
      double sum = 0;
      for (int i = 0; i < k; ++i)
        sum = sum + s[k * N + i] * s[i * N + j];
      s[k * N + j] = s[k * N + j] - sum;
    }
    for (int i = k + 1; i < N; ++i) {
      double sum = 0;
      for (int j = 0; j < k; ++j)
        sum = sum + s[i * N + j] * s[j * N + k];
      s[i * N + k] = (s[i * N + k] - sum) / s[k * N + k];
    }
  }

  for (int i = 0; i < N; ++i) {
    for (int j = 0; j < N; ++j) {
      if (i > j) {
        lower[i * N + j] = s[i * N + j];
        upper[i * N + j] = 0;
      } else if (i < j) {
        upper[i * N + j] = s[i * N + j];
        lower[i * N + j] = 0;
      } else {
        upper[i * N + j] = s[i * N + j];
        lower[i * N + j] = 1;
      }
    }
  }
}

void invert_lower(double *result, const double *lower) {
  for (int i = 0; i < N; ++i) {
    result[i * N + i] = 1;
    for (int k = i + 1; k < N; ++k)
      for (int j = i; j <= k - 1; ++j)
        result[k * N + i] =
            result[k * N + i] - lower[k * N + j] * result[j * N + i];
  }
}

bool invert_upper(double *result, const double *upper) {
  for (int i = 0; i < N; ++i)
    if (std::fabs(upper[i * N + i]) < DBL_EPSILON)
      return false;

  for (int i = 0; i < N; ++i) {
    result[i * N + i] = 1.0 / upper[i * N + i];
    for (int k = i - 1; k >= 0; --k) {
      double sum = 0;
      for (int j = k + 1; j <= i; ++j)
        sum = sum + upper[k * N + j] * result[j * N + i];
      result[k * N + i] = -sum / upper[k * N + k];
    }
  }
  return true;
}

} // namespace

void transpose(double *result, const double *source, int rows, int columns) {
  for (int i = 0; i < rows; ++i)
    for (int j = 0; j < columns; ++j)
      result[j * rows + i] = source[i * columns + j];
}

void multiply(double *result, const double *left, const double *right, int rows,
              int columns, int inner) {
  for (int m = 0; m < rows; ++m) {
    for (int n = 0; n < columns; ++n) {
      double sum = 0.0;
      for (int k = 0; k < inner; ++k)
        sum += left[m * inner + k] * right[k * columns + n];
      result[m * columns + n] = sum;
    }
  }
}

bool invert4(double *result, double *matrix) {
  double lower[N * N] = {0.0}, upper[N * N] = {0.0};
  double lowerInverse[N * N] = {0.0}, upperInverse[N * N] = {0.0};
  lu_factor(lower, upper, matrix);
  invert_lower(lowerInverse, lower);
  if (!invert_upper(upperInverse, upper))
    return false;
  multiply(result, upperInverse, lowerInverse, N, N, N);
  return true;
}

} // namespace solvers
} // namespace calibfit
