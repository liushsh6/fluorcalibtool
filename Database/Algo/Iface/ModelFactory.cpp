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

} // namespace

ModelHolder create_model(calib::FiitingAlgo algo, int polyDegree) {
  ModelHolder holder;
  switch (algo) {
  case calib::FiitingAlgo::Linear:
    holder.emplace<LinearModel>(ModelHolder::Tag::Linear);
    break;
  case calib::FiitingAlgo::Log:
    holder.emplace<LogModel>(ModelHolder::Tag::Log);
    break;
  case calib::FiitingAlgo::Exp:
    holder.emplace<ExpModel>(ModelHolder::Tag::Exp);
    break;
  case calib::FiitingAlgo::Power:
    holder.emplace<PowerModel>(ModelHolder::Tag::Power);
    break;
  case calib::FiitingAlgo::Hill:
    holder.emplace<HillModel>(ModelHolder::Tag::Hill);
    break;
  case calib::FiitingAlgo::Logist3P:
    holder.emplace<Logist3PModel>(ModelHolder::Tag::Logist3P);
    break;
  case calib::FiitingAlgo::Logist4P:
    holder.emplace<Logist4PModel>(ModelHolder::Tag::Logist4P);
    break;
  case calib::FiitingAlgo::Logist5P:
    holder.emplace<Logist5PModel>(ModelHolder::Tag::Logist5P);
    break;
  case calib::FiitingAlgo::Exp5P:
    holder.emplace<Exp5PModel>(ModelHolder::Tag::Exp5P);
    break;
  case calib::FiitingAlgo::MMF:
    holder.emplace<MMFModel>(ModelHolder::Tag::MMF);
    break;
  case calib::FiitingAlgo::Poly:
    holder.emplace<PolyModel>(ModelHolder::Tag::Poly,
                              normalize_poly_degree(polyDegree));
    break;
  case calib::FiitingAlgo::MultiLine:
    holder.emplace<MultiLineModel>(ModelHolder::Tag::MultiLine);
    break;
  case calib::FiitingAlgo::SplineCubic:
    holder.emplace<SplineCubicModel>(ModelHolder::Tag::SplineCubic);
    break;
  }
  return holder;
}

} // namespace fitting
