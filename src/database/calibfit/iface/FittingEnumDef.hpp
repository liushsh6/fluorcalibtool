#pragma once

namespace calibfit {

enum class FittingAlgo : int {
  Linear = 1,
  Log = 2,
  Exp = 3,
  Power = 4,
  Hill = 5,
  Logist3P = 6,
  Logist4P = 7,
  Logist5P = 8,
  Exp5P = 9,
  MMF = 10,
  SplineCubic = 11, // Piecewise cubic polynomial (natural cubic spline)
  MultiLine = 12,   // Continuous piecewise linear regression
  Poly = 13,        // Piecewise quadratic polynomial
};

} // namespace calibfit
