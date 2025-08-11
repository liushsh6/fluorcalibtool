#ifndef ALGOAGENT_H
#define ALGOAGENT_H

#include "Algorithm/Fitting/Exp5PModel.h"
#include "Algorithm/Fitting/Interface/FitModel.h"
#include "Algorithm/Fitting/Interface/FittingEnumDef.h"
#include "Algorithm/Fitting/LineModel.h"
#include "Algorithm/Fitting/Log4PModel.h"
#include "Algorithm/Fitting/Log5PModel.h"
#include "Algorithm/Fitting/MultiLineModel.h"
#include "Algorithm/Fitting/Poly5PModel.h"
#include "Algorithm/Fitting/PolyModel.h"
#include "Algorithm/Fitting/SplineModel.h"

namespace calib {
inline QSharedPointer<FitModel> create(calib::FiitingAlgo algo, int power = 3) {
  QSharedPointer<FitModel> fitModel;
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
      fitModel.reset(new Log4PModel());
      break;
    case calib::FiitingAlgo::Logistic5P:
      fitModel.reset(new Log5PModel());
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
  }
  return fitModel;
}

}  // namespace calib

#endif  // ALGOAGENT_H
