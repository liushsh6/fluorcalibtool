#include "PcModelAdapter.hpp"

#include <limits>

#include "ModelText.hpp"
#include "fitting.pb.h"

namespace calibfit {

void PcModelAdapter::getDomain(double &low, double &high) const {
  low = m_engine.domain().low;
  high = m_engine.domain().high;
}

double PcModelAdapter::calculate_deviation_r2() const {
  double r2;
  if (m_x.size() != m_y.size() || m_x.size() < 2 ||
      !m_engine.deviationR2(m_x.data(), m_y.data(), m_x.size(), r2))
    return std::numeric_limits<double>::quiet_NaN();
  return r2;
}

std::vector<double> PcModelAdapter::segmentDeviationR2() const {
  if (!m_engine.ready())
    return {};
  const auto &c = coefficients();
  std::vector<double> result(c.segment_count,
                             std::numeric_limits<double>::quiet_NaN());
  if (m_x.size() != m_y.size())
    return result;
  for (int segment = 0; segment < c.segment_count; ++segment) {
    std::vector<double> x, y;
    for (std::size_t i = 0; i < m_x.size(); ++i) {
      if (&segment_at(c, m_x[i]) != &c.segments[segment])
        continue;
      x.push_back(m_x[i]);
      y.push_back(m_y[i]);
    }
    double r2;
    if (m_engine.deviationR2(x.data(), y.data(), x.size(), r2))
      result[segment] = r2;
  }
  return result;
}

std::string PcModelAdapter::toString() const {
  if (!m_engine.ready())
    return std::string();
  return model_text(m_engine.algo(), m_engine.coefficients(),
                    m_engine.domain());
}

std::vector<double> PcModelAdapter::breakpoints() const {
  std::vector<double> knots;
  if (m_engine.ready()) {
    const Coefficients &c = m_engine.coefficients();
    for (int i = 1; i < c.segment_count; ++i)
      knots.push_back(c.segments[i].x0);
  }
  return knots;
}

unsigned PcModelAdapter::polynomialDegree() const {
  return m_engine.ready() ? m_engine.coefficients().degree : 0u;
}

bool PcModelAdapter::fit(FittingAlgo algo, const std::vector<double> &x,
                         const std::vector<double> &y,
                         const std::vector<double> &breakpoints,
                         unsigned polynomialDegree,
                         FitDiagnostics *diagnostics) {
  if (x.size() != y.size() || x.empty()) {
    if (diagnostics) {
      *diagnostics = FitDiagnostics();
      diagnostics->status = FitStatus::InvalidInput;
    }
    return false;
  }
  FitOptions options;
  options.knots = breakpoints.data();
  options.knot_count = breakpoints.size();
  options.degree = polynomialDegree;
  if (!m_engine.fit(algo, x.data(), y.data(), x.size(), options, diagnostics))
    return false;
  m_x = x;
  m_y = y;
  return true;
}

bool PcModelAdapter::create(FittingAlgo algo,
                            const std::vector<std::uint8_t> &calibPara) {
  if (!m_engine.load(algo, calibPara.data(), calibPara.size()))
    return false;
  m_x.clear();
  m_y.clear();
  return true;
}

bool PcModelAdapter::create(FittingAlgo algo,
                            const Coefficients &coefficients) {
  if (!m_engine.load(algo, coefficients))
    return false;
  m_x.clear();
  m_y.clear();
  return true;
}

bool PcModelAdapter::serialize(std::vector<std::uint8_t> &bytes) const {
  bytes.assign(Limits::max_proto_bytes, 0u);
  std::size_t written = 0;
  if (!m_engine.save(bytes.data(), bytes.size(), &written))
    return false;
  bytes.resize(written);
  return true;
}

void PcModelAdapter::setPoint(const std::vector<double> &x,
                              const std::vector<double> &y) {
  m_x = x;
  m_y = y;
}

bool PcModelAdapter::createFromProto(const fluor::Fitting &message) {
  if (!message.has_coefficients())
    return false;
  const std::string blob = message.coefficients().SerializeAsString();
  if (!create(static_cast<FittingAlgo>(message.method()),
              std::vector<std::uint8_t>(blob.begin(), blob.end())))
    return false;
  setDomain(message.linemin(), message.linemax());
  return true;
}

bool PcModelAdapter::toProto(fluor::Fitting &message) const {
  std::vector<std::uint8_t> blob;
  if (!serialize(blob))
    return false;
  message.Clear();
  message.set_method(static_cast<std::int32_t>(m_engine.algo()));
  message.set_linemin(static_cast<float>(m_engine.domain().low));
  message.set_linemax(static_cast<float>(m_engine.domain().high));
  return message.mutable_coefficients()->ParseFromArray(blob.data(),
                                                        int(blob.size()));
}

} // namespace calibfit
