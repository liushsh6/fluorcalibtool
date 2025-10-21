#ifndef ALGOAGENT_H
#define ALGOAGENT_H

#include "Algorithm/Fitting/Exp5PModel.h"
#include "Algorithm/Fitting/ExpModel.h"
#include "Algorithm/Fitting/HillModel.h"
#include "Algorithm/Fitting/Interface/FitModel.h"
#include "Algorithm/Fitting/Interface/FittingEnumDef.h"
#include "Algorithm/Fitting/LineModel.h"
#include "Algorithm/Fitting/LogModel.h"
#include "Algorithm/Fitting/Logist3PModel.h"
#include "Algorithm/Fitting/Logist4PModel.h"
#include "Algorithm/Fitting/Logist5PModel.h"
#include "Algorithm/Fitting/MMFModel.h"
#include "Algorithm/Fitting/MultiLineModel.h"
#include "Algorithm/Fitting/Poly5PModel.h"
#include "Algorithm/Fitting/PolyModel.h"
#include "Algorithm/Fitting/PowerModel.h"
#include "Algorithm/Fitting/SplineModel.h"

namespace calib {
inline QSharedPointer<FitModel> create(calib::FiitingAlgo algo, int power = 3) {
  QSharedPointer<FitModel> fitModel;

#if 0
  switch (algo) {
    case calib::FiitingAlgo::Linear:
      fitModel.reset(new LineModel());
      break;
    case calib::FiitingAlgo::Ploynomial:
      fitModel.reset(new PolyModel(power));
      break;
    case calib::FiitingAlgo::Spline:
      fitModel.reset(new SplineModel());
      break;
    case calib::FiitingAlgo::Logistic4P:
      fitModel.reset(new Logist4PModel());
      break;
    case calib::FiitingAlgo::Logistic5P:
      fitModel.reset(new Logist5PModel());
      break;
    case calib::FiitingAlgo::Logistic5PExp:
      fitModel.reset(new Exp5PModel());
      break;
    case calib::FiitingAlgo::MultiLine:
      fitModel.reset(new MultiLineModel());
      break;
    case calib::FiitingAlgo::Ploynomial5P:
      fitModel.reset(new Poly5PModel());
      break;
    case FiitingAlgo::Logistic3P:
      fitModel.reset(new Logist3PModel());
      break;
    case FiitingAlgo::MMFModel:
      fitModel.reset(new MMFModel());
      break;
    case FiitingAlgo::Logarithm:
      fitModel.reset(new LogModel());
      break;
    case FiitingAlgo::Power:
      fitModel.reset(new PowerModel());
      break;
    case FiitingAlgo::Exponential:
      fitModel.reset(new ExpModel());
      break;
    case FiitingAlgo::Hill:
      fitModel.reset(new HillModel());
      break;
  }

#endif

  return fitModel;
}

} // namespace calib

#endif // ALGOAGENT_H
