#include "ModelCodec.hpp"

#include "fitting.pb.h"

namespace calibfit {
namespace codec {

bool encode(const Coefficients &coefficients, std::uint8_t *buffer,
            std::size_t capacity, std::size_t *written) {
  if (!coefficients_valid(coefficients))
    return false;
  fluor::Coefficients message;
  for (int i = 0; i < coefficients.scalar_count; ++i)
    message.add_scalars(coefficients.scalars[i]);
  for (int i = 0; i < coefficients.segment_count; ++i) {
    const Segment &source = coefficients.segments[i];
    fluor::Segment *segment = message.add_segments();
    segment->set_x0(source.x0);
    for (int j = 0; j < coefficients.coeff_count; ++j)
      segment->add_coeffs(source.coeffs[j]);
  }
  message.set_degree(coefficients.degree);

  const std::size_t size = message.ByteSizeLong();
  if (size > capacity || !message.SerializeToArray(buffer, int(size)))
    return false;
  if (written)
    *written = size;
  return true;
}

bool decode(const std::uint8_t *data, std::size_t size,
            Coefficients &coefficients) {
  fluor::Coefficients message;
  if (!message.ParseFromArray(data, int(size)))
    return false;
  if (std::size_t(message.scalars_size()) > Limits::max_scalars ||
      std::size_t(message.segments_size()) > Limits::max_spline_segments ||
      message.degree() > Limits::max_segment_coefficients)
    return false;

  Coefficients decoded = Coefficients();
  decoded.scalar_count = std::uint8_t(message.scalars_size());
  for (int i = 0; i < message.scalars_size(); ++i)
    decoded.scalars[i] = message.scalars(i);

  decoded.segment_count = std::uint8_t(message.segments_size());
  decoded.degree = std::uint8_t(message.degree());
  for (int i = 0; i < message.segments_size(); ++i) {
    const fluor::Segment &source = message.segments(i);
    if (std::size_t(source.coeffs_size()) > Limits::max_segment_coefficients ||
        (i && source.coeffs_size() != decoded.coeff_count))
      return false;
    decoded.coeff_count = std::uint8_t(source.coeffs_size());
    decoded.segments[i].x0 = source.x0();
    for (int j = 0; j < source.coeffs_size(); ++j)
      decoded.segments[i].coeffs[j] = source.coeffs(j);
  }
  if (!coefficients_valid(decoded))
    return false;
  coefficients = decoded;
  return true;
}

} // namespace codec
} // namespace calibfit
