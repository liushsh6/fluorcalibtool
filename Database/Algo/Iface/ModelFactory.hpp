#pragma once

#include <utility>
#include <variant>

#include "CalibIface.hpp"

#include "../1.LinearModel.hpp"
#include "../10.MMFModel.hpp"
#include "../11.PolyModel.hpp"
#include "../12.MultiLineModel.hpp"
#include "../13.SplineCubicModel.hpp"
#include "../2.LogModel.hpp"
#include "../3.ExpModel.hpp"
#include "../4.PowerModel.hpp"
#include "../5.Hill.hpp"
#include "../6.Logist3PModel.hpp"
#include "../7.Logist4PModel.hpp"
#include "../8.Logist5PModel.hpp"
#include "../9.Exp5PModel.hpp"

namespace fitting {

using ModelVariant =
    std::variant<LinearModel, LogModel, ExpModel, PowerModel, HillModel,
                 Logist3PModel, Logist4PModel, Logist5PModel, Exp5PModel,
                 MMFModel, PolyModel, MultiLineModel, SplineCubicModel>;

ModelVariant create_model(calib::FiitingAlgo algo, int polyDegree = 3);

template <typename Fn>
decltype(auto) visit_model(ModelVariant &model, Fn &&fn) {
  return std::visit(
      [&](auto &impl) -> decltype(auto) {
        return std::forward<Fn>(fn)(impl);
      },
      model);
}

template <typename Fn>
decltype(auto) visit_model(const ModelVariant &model, Fn &&fn) {
  return std::visit(
      [&](const auto &impl) -> decltype(auto) {
        return std::forward<Fn>(fn)(impl);
      },
      model);
}

} // namespace fitting
