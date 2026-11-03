#pragma once

#include <cstddef>
#include <cstdint>

#include "../core/Coefficients.hpp"

namespace calibfit {
namespace codec {

// Serialized Coefficients, the payload stored in the calib_para column.
// Exactly one backend is linked: ModelCodecProtobuf.cpp on the PC and
// ModelCodecNanopb.cpp on firmware.
bool encode(const Coefficients &coefficients, std::uint8_t *buffer,
            std::size_t capacity, std::size_t *written);
bool decode(const std::uint8_t *data, std::size_t size,
            Coefficients &coefficients);

}  // namespace codec
}  // namespace calibfit
