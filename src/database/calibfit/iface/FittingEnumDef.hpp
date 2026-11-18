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
  Logist5P = 8, // Standard 5PL: d + (a-d) / (1 + (x/c)^b)^e
  Exp5P = 9,
  MMF = 10,
  SplineCubic = 11, // C2 cubic regression spline; no natural-end constraints
  MultiLine = 12,   // Continuous piecewise linear regression
  Poly = 13,        // Degree-2..5 polynomial regression with optional knots
};

} // namespace calibfit
