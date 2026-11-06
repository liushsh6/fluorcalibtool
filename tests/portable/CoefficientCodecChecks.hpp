#pragma once
#include "database/calibfit/codec/ModelCodec.hpp"

// The same checks run against the real protobuf and nanopb backends.
inline bool coefficientCodecChecks() {
  using namespace calibfit;
  Coefficients c = {};
  c.scalar_count = 2;
  c.scalars[0] = 2;
  c.scalars[1] = 3;
  std::uint8_t bytes[Limits::max_proto_bytes];
  std::size_t size = 0;
  if (!codec::encode(c, bytes, sizeof(bytes), &size))
    return false;
  Coefficients decoded = {};
  if (!codec::decode(bytes, size, decoded) || decoded.scalar_count != 2 ||
      decoded.scalars[1] != 3)
    return false;
  c.degree = 255;
  if (codec::encode(c, bytes, sizeof(bytes), &size))
    return false;
  c.degree = 0;
  c.coeff_count = 2;
  if (codec::encode(c, bytes, sizeof(bytes), &size))
    return false;
  // Packed scalars {2,3} plus forbidden scalar degree=2.
  const std::uint8_t malformed[] = {0x0a, 8, 0,    0,    0,    0x40,
                                    0,    0, 0x40, 0x40, 0x18, 2};
  decoded.scalars[0] = 77;
  if (codec::decode(malformed, sizeof(malformed), decoded) ||
      decoded.scalars[0] != 77)
    return false;
  c = Coefficients();
  c.segment_count = 1;
  c.coeff_count = 2;
  c.segments[0].coeffs[1] = 1;
  if (!codec::encode(c, bytes, sizeof(bytes), &size) ||
      !codec::decode(bytes, size, decoded))
    return false;
  c.degree = 255;
  if (codec::encode(c, bytes, sizeof(bytes), &size))
    return false;
  return true;
}
