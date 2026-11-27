#include "McuModelAdapter.hpp"

#include <pb_decode.h>
#include <pb_encode.h>

#include <cstring>
#include <limits>

namespace calibfit {

void McuModelAdapter::getDomain(double &low, double &high) const {
  low = m_engine.domain().low;
  high = m_engine.domain().high;
}

double McuModelAdapter::calculate_deviation_r2() const {
  double r2 = std::numeric_limits<double>::quiet_NaN();
  if (!m_engine.deviationR2(m_x, m_y, m_n, r2))
    return std::numeric_limits<double>::quiet_NaN();
  return r2;
}

bool McuModelAdapter::fit(FittingAlgo algo, const double *x, const double *y,
                          std::size_t n, const FitOptions &options,
                          FitDiagnostics *diagnostics) {
  if (!m_engine.fit(algo, x, y, n, options, diagnostics))
    return false;
  setPoint(x, y, n);
  return true;
}

bool McuModelAdapter::create(FittingAlgo algo, const std::uint8_t *bytes,
                             std::size_t size) {
  if (!m_engine.load(algo, bytes, size))
    return false;
  setPoint(nullptr, nullptr, 0);
  return true;
}

bool McuModelAdapter::serialize(std::uint8_t *buffer, std::size_t capacity,
                                std::size_t *written) const {
  return m_engine.save(buffer, capacity, written);
}

void McuModelAdapter::setPoint(const double *x, const double *y,
                               std::size_t n) {
  m_x = x;
  m_y = y;
  m_n = n;
}

bool McuModelAdapter::createFromProto(const fluor_Fitting &message) {
  if (!message.has_coefficients)
    return false;
  std::uint8_t bytes[Limits::max_proto_bytes];
  pb_ostream_t stream = pb_ostream_from_buffer(bytes, sizeof(bytes));
  if (!pb_encode(&stream, fluor_Coefficients_fields, &message.coefficients))
    return false;
  if (!create(static_cast<FittingAlgo>(message.method), bytes,
              stream.bytes_written))
    return false;
  setDomain(message.lineMin, message.lineMax);
  return true;
}

bool McuModelAdapter::toProto(fluor_Fitting &message) const {
  std::uint8_t bytes[Limits::max_proto_bytes];
  std::size_t size = 0;
  if (!m_engine.save(bytes, sizeof(bytes), &size))
    return false;

  std::memset(&message, 0, sizeof(message));
  message.method = static_cast<std::int32_t>(m_engine.algo());
  message.lineMin = static_cast<float>(m_engine.domain().low);
  message.lineMax = static_cast<float>(m_engine.domain().high);
  message.has_coefficients = true;
  pb_istream_t stream = pb_istream_from_buffer(bytes, size);
  return pb_decode(&stream, fluor_Coefficients_fields, &message.coefficients);
}

} // namespace calibfit
