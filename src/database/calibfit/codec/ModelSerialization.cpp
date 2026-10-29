#include "PbAdapters.hpp"
#include <cstddef>
#include <cstdint>
namespace calibfit { namespace codec_detail {
bool serialize_params(FittingAlgo algo,const void* p,
                      std::uint8_t* buf,std::size_t cap,std::size_t* written) {
  if(!p)return false;
  switch(algo) {
    case FittingAlgo::Linear:
      return LinearAdapter::serialize(*static_cast<const core::ParamsLinear*>(p),buf,cap,written);
    case FittingAlgo::Log:
      return LogAdapter::serialize(*static_cast<const core::ParamsLog*>(p),buf,cap,written);
    case FittingAlgo::Exp:
      return ExpAdapter::serialize(*static_cast<const core::ParamsExp*>(p),buf,cap,written);
    case FittingAlgo::Power:
      return PowerAdapter::serialize(*static_cast<const core::ParamsPower*>(p),buf,cap,written);
    case FittingAlgo::Hill:
      return HillAdapter::serialize(*static_cast<const core::ParamsHill*>(p),buf,cap,written);
    case FittingAlgo::Logist3P:
      return Logist3PAdapter::serialize(*static_cast<const core::ParamsLogist3P*>(p),buf,cap,written);
    case FittingAlgo::Logist4P:
      return Logist4PAdapter::serialize(*static_cast<const core::ParamsLogist4P*>(p),buf,cap,written);
    case FittingAlgo::Logist5P:
      return Logist5PAdapter::serialize(*static_cast<const core::ParamsLogist5P*>(p),buf,cap,written);
    case FittingAlgo::Exp5P:
      return Exp5PAdapter::serialize(*static_cast<const core::ParamsExp5P*>(p),buf,cap,written);
    case FittingAlgo::MMF:
      return MMFAdapter::serialize(*static_cast<const core::ParamsMMF*>(p),buf,cap,written);
    case FittingAlgo::SplineCubic:
      return SplineAdapter::serialize(*static_cast<const core::ParamsSplineCubic*>(p),buf,cap,written);
    case FittingAlgo::MultiLine:
      return MultiLineAdapter::serialize(*static_cast<const core::ParamsMultiLine*>(p),buf,cap,written);
    case FittingAlgo::Poly:
      return PolyAdapter::serialize(*static_cast<const core::ParamsPoly*>(p),buf,cap,written);
    default: return false;
  }
}
bool parse_params(FittingAlgo algo,void* p,const std::uint8_t* buf,std::size_t n) {
  if(!p)return false;
  switch(algo) {
    case FittingAlgo::Linear:
      return LinearAdapter::parse(*static_cast<core::ParamsLinear*>(p),buf,n);
    case FittingAlgo::Log:
      return LogAdapter::parse(*static_cast<core::ParamsLog*>(p),buf,n);
    case FittingAlgo::Exp:
      return ExpAdapter::parse(*static_cast<core::ParamsExp*>(p),buf,n);
    case FittingAlgo::Power:
      return PowerAdapter::parse(*static_cast<core::ParamsPower*>(p),buf,n);
    case FittingAlgo::Hill:
      return HillAdapter::parse(*static_cast<core::ParamsHill*>(p),buf,n);
    case FittingAlgo::Logist3P:
      return Logist3PAdapter::parse(*static_cast<core::ParamsLogist3P*>(p),buf,n);
    case FittingAlgo::Logist4P:
      return Logist4PAdapter::parse(*static_cast<core::ParamsLogist4P*>(p),buf,n);
    case FittingAlgo::Logist5P:
      return Logist5PAdapter::parse(*static_cast<core::ParamsLogist5P*>(p),buf,n);
    case FittingAlgo::Exp5P:
      return Exp5PAdapter::parse(*static_cast<core::ParamsExp5P*>(p),buf,n);
    case FittingAlgo::MMF:
      return MMFAdapter::parse(*static_cast<core::ParamsMMF*>(p),buf,n);
    case FittingAlgo::SplineCubic:
      return SplineAdapter::parse(*static_cast<core::ParamsSplineCubic*>(p),buf,n);
    case FittingAlgo::MultiLine:
      return MultiLineAdapter::parse(*static_cast<core::ParamsMultiLine*>(p),buf,n);
    case FittingAlgo::Poly:
      return PolyAdapter::parse(*static_cast<core::ParamsPoly*>(p),buf,n);
    default: return false;
  }
}
} } // namespace calibfit::codec_detail
