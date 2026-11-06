#include "ModelFactory.hpp"

#include "../models/Exp5PModel.hpp"
#include "../models/ExpModel.hpp"
#include "../models/HillModel.hpp"
#include "../models/LinearModel.hpp"
#include "../models/LogModel.hpp"
#include "../models/Logist3PModel.hpp"
#include "../models/Logist4PModel.hpp"
#include "../models/Logist5PModel.hpp"
#include "../models/MMFModel.hpp"
#include "../models/MultiLineModel.hpp"
#include "../models/PolyModel.hpp"
#include "../models/PowerModel.hpp"
#include "../models/SplineCubicModel.hpp"

namespace calibfit {

namespace {

// Constant-initialized: firmware cannot rely on static constructors.
const LinearModel kLinear;
const LogModel kLog;
const ExpModel kExp;
const PowerModel kPower;
const HillModel kHill;
const Logist3PModel kLogist3P;
const Logist4PModel kLogist4P;
const Logist5PModel kLogist5P;
const Exp5PModel kExp5P;
const MMFModel kMMF;
const SplineCubicModel kSplineCubic;
const MultiLineModel kMultiLine;
const PolyModel kPoly;

} // namespace

const ICalibModel *model_for(FittingAlgo algo) {
  switch (algo) {
  case FittingAlgo::Linear:
    return &kLinear;
  case FittingAlgo::Log:
    return &kLog;
  case FittingAlgo::Exp:
    return &kExp;
  case FittingAlgo::Power:
    return &kPower;
  case FittingAlgo::Hill:
    return &kHill;
  case FittingAlgo::Logist3P:
    return &kLogist3P;
  case FittingAlgo::Logist4P:
    return &kLogist4P;
  case FittingAlgo::Logist5P:
    return &kLogist5P;
  case FittingAlgo::Exp5P:
    return &kExp5P;
  case FittingAlgo::MMF:
    return &kMMF;
  case FittingAlgo::SplineCubic:
    return &kSplineCubic;
  case FittingAlgo::MultiLine:
    return &kMultiLine;
  case FittingAlgo::Poly:
    return &kPoly;
  }
  return nullptr;
}

} // namespace calibfit
