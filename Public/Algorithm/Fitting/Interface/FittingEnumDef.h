#ifndef FITTINGENUMDEF_H
#define FITTINGENUMDEF_H

namespace calib {

enum class FiitingAlgo : int {
  Linear = 1,

  Log = 2,
  Logarithm = Log,

  Exp = 3,
  Exponential = Exp,

  Power = 4,
  Hill = 5,

  Logist3P = 6,
  Logistic3P = Logist3P,

  Logist4P = 7,
  Logistic4P = Logist4P,

  Logist5P = 8,
  Logistic5P = Logist5P,

  Exp5P = 9,
  Logistic5PExp = Exp5P,

  MMF = 10,
  MMFModel = MMF,

  Poly = 11,
  Ploynomial = Poly,
  Ploynomial5P = Poly,

  MultiLine = 12,

  SplineCubic = 13,
  Spline = SplineCubic
};

}

#endif // FITTINGENUMDEF_H
