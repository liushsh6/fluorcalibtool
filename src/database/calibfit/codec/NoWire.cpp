#include "../core/ModelParameters.hpp"
// Link this translation unit ONLY when a product intentionally has no
// persistent calibration message format. Never link it with ModelSerialization.
namespace calibfit { namespace codec_detail {
bool serialize_params(FittingAlgo,const void*,std::uint8_t*,
                      std::size_t,std::size_t*) { return false; }
bool parse_params(FittingAlgo,void*,const std::uint8_t*,std::size_t) {
  return false;
}
}}
