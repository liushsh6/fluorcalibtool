#define CALIBFIT_NO_WIRE 1
#define CALIBFIT_STATIC_ONLY 1
// This file intentionally imports no generated protobuf/nanopb headers.
#include "database/calibfit/models/1.LinearModel.hpp"
#include "database/calibfit/models/2.LogModel.hpp"
#include "database/calibfit/models/3.ExpModel.hpp"
#include "database/calibfit/models/4.PowerModel.hpp"
#include "database/calibfit/models/5.HillModel.hpp"
#include "database/calibfit/models/6.Logist3PModel.hpp"
#include "database/calibfit/models/7.Logist4PModel.hpp"
#include "database/calibfit/models/8.Logist5PModel.hpp"
#include "database/calibfit/models/9.Exp5PModel.hpp"
#include "database/calibfit/models/10.MMFModel.hpp"
#include "database/calibfit/models/11.SplineCubicModel.hpp"
#include "database/calibfit/models/12.MultiLineModel.hpp"
#include "database/calibfit/models/13.PolyModel.hpp"
#include "database/calibfit/iface/ModelFactory.hpp"
#include <type_traits>
static_assert(std::is_same<calibfit::LinearModel::Params,
                            calibfit::core::ParamsLinear>::value,
              "Model coefficients must be protocol-free native types");
static_assert(std::is_same<calibfit::PolyModel::Params,
                            calibfit::core::ParamsPoly>::value,
              "Piecewise model coefficients must be protocol-free");
static_assert(sizeof(calibfit::PolyModel)<1024,"MCU model memory budget");
