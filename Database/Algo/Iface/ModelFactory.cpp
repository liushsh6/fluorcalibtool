#include "ModelFactory.hpp"

namespace fitting {

namespace {

int normalize_poly_degree(int degree) {
  if (degree < 1)
    degree = 1;
  if (degree > static_cast<int>(Limits::max_poly_degree))
    degree = static_cast<int>(Limits::max_poly_degree);
  return degree;
}

ModelVariant make_poly(int degree) {
  return ModelVariant{std::in_place_type<PolyModel>,
                      normalize_poly_degree(degree)};
}

} // namespace

ModelVariant create_model(calib::FiitingAlgo algo, int polyDegree) {
  switch (algo) {
  case calib::FiitingAlgo::Linear:
    return ModelVariant{std::in_place_type<LinearModel>};
  case calib::FiitingAlgo::Log:
    return ModelVariant{std::in_place_type<LogModel>};
  case calib::FiitingAlgo::Exp:
    return ModelVariant{std::in_place_type<ExpModel>};
  case calib::FiitingAlgo::Power:
    return ModelVariant{std::in_place_type<PowerModel>};
  case calib::FiitingAlgo::Hill:
    return ModelVariant{std::in_place_type<HillModel>};
  case calib::FiitingAlgo::Logist3P:
    return ModelVariant{std::in_place_type<Logist3PModel>};
  case calib::FiitingAlgo::Logist4P:
    return ModelVariant{std::in_place_type<Logist4PModel>};
  case calib::FiitingAlgo::Logist5P:
    return ModelVariant{std::in_place_type<Logist5PModel>};
  case calib::FiitingAlgo::Exp5P:
    return ModelVariant{std::in_place_type<Exp5PModel>};
  case calib::FiitingAlgo::MMF:
    return ModelVariant{std::in_place_type<MMFModel>};
  case calib::FiitingAlgo::Poly:
    return make_poly(polyDegree);
  case calib::FiitingAlgo::MultiLine:
    return ModelVariant{std::in_place_type<MultiLineModel>};
  case calib::FiitingAlgo::SplineCubic:
    return ModelVariant{std::in_place_type<SplineCubicModel>};
  }
  return ModelVariant{std::in_place_type<LinearModel>};
}

} // namespace fitting
