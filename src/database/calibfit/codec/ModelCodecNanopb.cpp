#include "ModelCodec.hpp"

#include <pb_decode.h>
#include <pb_encode.h>

#include "fitting.pb.h"

namespace calibfit {
namespace codec {

bool encode(const Coefficients &coefficients, std::uint8_t *buffer,
            std::size_t capacity, std::size_t *written) {
  if (!coefficients_valid(coefficients))
    return false;
  fluor_Coefficients message = fluor_Coefficients_init_zero;
  message.scalars_count = coefficients.scalar_count;
  for (int i = 0; i < coefficients.scalar_count; ++i)
    message.scalars[i] = coefficients.scalars[i];
  message.segments_count = coefficients.segment_count;
  for (int i = 0; i < coefficients.segment_count; ++i) {
    message.segments[i].x0 = coefficients.segments[i].x0;
    message.segments[i].coeffs_count = coefficients.coeff_count;
    for (int j = 0; j < coefficients.coeff_count; ++j)
      message.segments[i].coeffs[j] = coefficients.segments[i].coeffs[j];
  }
  message.degree = coefficients.degree;

  pb_ostream_t stream = pb_ostream_from_buffer(buffer, capacity);
  if (!pb_encode(&stream, fluor_Coefficients_fields, &message))
    return false;
  if (written)
    *written = stream.bytes_written;
  return true;
}

bool decode(const std::uint8_t *data, std::size_t size,
            Coefficients &coefficients) {
  fluor_Coefficients message = fluor_Coefficients_init_zero;
  pb_istream_t stream = pb_istream_from_buffer(data, size);
  if (!pb_decode(&stream, fluor_Coefficients_fields, &message))
    return false;
  if (message.degree > Limits::max_segment_coefficients)
    return false;

  Coefficients decoded = Coefficients();
  decoded.scalar_count = std::uint8_t(message.scalars_count);
  for (int i = 0; i < decoded.scalar_count; ++i)
    decoded.scalars[i] = message.scalars[i];

  decoded.segment_count = std::uint8_t(message.segments_count);
  decoded.degree = std::uint8_t(message.degree);
  for (int i = 0; i < decoded.segment_count; ++i) {
    const fluor_Segment &source = message.segments[i];
    if (i && source.coeffs_count != decoded.coeff_count)
      return false;
    decoded.coeff_count = std::uint8_t(source.coeffs_count);
    decoded.segments[i].x0 = source.x0;
    for (int j = 0; j < decoded.coeff_count; ++j)
      decoded.segments[i].coeffs[j] = source.coeffs[j];
  }
  if (!coefficients_valid(decoded))
    return false;
  coefficients = decoded;
  return true;
}

} // namespace codec
} // namespace calibfit
