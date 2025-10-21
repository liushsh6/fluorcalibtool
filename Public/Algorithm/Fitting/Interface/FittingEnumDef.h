#ifndef FITTINGENUMDEF_H
#define FITTINGENUMDEF_H

namespace calib {

enum class FiitingAlgo {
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
  Poly = 11,
  MultiLine = 12,
  SplineCubic = 13,
};

}

#endif // FITTINGENUMDEF_H
