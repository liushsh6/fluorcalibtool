#include "CalibEngine.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "../codec/ModelCodec.hpp"
#include "ModelFactory.hpp"

namespace calibfit {

namespace {

const double kNaN = std::numeric_limits<double>::quiet_NaN();

} // namespace

void CalibEngine::adopt(const ICalibModel *model, FittingAlgo algo) {
  m_model = model;
  m_algo = algo;
  m_active = 1 - m_active;
}

bool CalibEngine::fit(FittingAlgo algo, const double *x, const double *y,
                      std::size_t n, const FitOptions &options,
                      FitDiagnostics *diagnostics) {
  FitDiagnostics unused;
  FitDiagnostics &report = diagnostics ? *diagnostics : unused;
  report = FitDiagnostics();
  report.status = FitStatus::InvalidInput;
  const ICalibModel *model = model_for(algo);
  if (!model || !x || !y || !model->accepts(options) ||
      n < model->min_points(options) || n > Limits::max_points)
    return false;
  // A calibration must use every displayed point; silently dropping bad
  // samples changes the regression and masks missing measurements.
  for (std::size_t i = 0; i < n; ++i)
    if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
      return false;

  Coefficients &next = spare();
  next = Coefficients();
  if (!model->fit_with_diagnostics(x, y, n, options, next, report))
    return false;
  report.status = FitStatus::NumericalFailure;
  if (!model->valid(next))
    return false;
  // Optimizers can report success while the curve is undefined at a sample.
  for (std::size_t i = 0; i < n; ++i)
    if (!std::isfinite(model->forward(next, x[i])))
      return false;
  const Domain samples(*std::min_element(x, x + n),
                       *std::max_element(x, x + n));
  if (!model->valid_on_domain(next, samples)) {
    report.status = FitStatus::NonInvertible;
    return false;
  }
  adopt(model, algo);
  if (!m_domainConfigured)
    m_domain = samples;
  report.status = FitStatus::Success;
  return true;
}

bool CalibEngine::load(FittingAlgo algo, const std::uint8_t *bytes,
                       std::size_t size) {
  const ICalibModel *model = model_for(algo);
  if (!model || !bytes || size == 0)
    return false;
  Coefficients &next = spare();
  if (!codec::decode(bytes, size, next) || !model->valid(next))
    return false;
  adopt(model, algo);
  return true;
}

bool CalibEngine::load(FittingAlgo algo, const Coefficients &coefficients) {
  const ICalibModel *model = model_for(algo);
  if (!model || !model->valid(coefficients))
    return false;
  spare() = coefficients;
  adopt(model, algo);
  return true;
}

bool CalibEngine::save(std::uint8_t *buffer, std::size_t capacity,
                       std::size_t *written) const {
  return ready() && codec::encode(coefficients(), buffer, capacity, written);
}

double CalibEngine::forward(double x) const {
  return ready() ? m_model->forward(coefficients(), x) : kNaN;
}

double CalibEngine::inverse(double y, double calibrationFactor) const {
  if (!ready() || !std::isfinite(y) || !std::isfinite(calibrationFactor) ||
      calibrationFactor <= 0.0)
    return kNaN;
  if (m_domain.valid() && !m_model->valid_on_domain(coefficients(), m_domain))
    return kNaN;
  if (m_domain.valid() && m_domain.low == m_domain.high)
    return m_domain.low;

  // Bounded solvers work in raw concentration units. Convert the final
  // measuring range before inversion so they cannot clamp prematurely.
  Domain rawDomain = m_domain;
  if (m_domain.valid() && calibrationFactor != 1.0) {
    rawDomain = Domain(m_domain.low / calibrationFactor,
                       m_domain.high / calibrationFactor);
    if (!rawDomain.valid() || rawDomain.low == rawDomain.high)
      return kNaN;
    // Keep the inverse on the same continuous monotone branch as the
    // configured curve, even when the raw search range is disjoint.
    const Domain branch(std::min(m_domain.low, rawDomain.low),
                        std::max(m_domain.high, rawDomain.high));
    if (!m_model->valid_on_domain(coefficients(), branch))
      return kNaN;
  }
  const double raw = m_model->inverse(coefficients(), y, rawDomain);
  return m_domain.clamp(raw * calibrationFactor);
}

bool CalibEngine::deviationR2(const double *x, const double *y, std::size_t n,
                             double &result) const {
  if (!ready() || !x || !y || n < 2)
    return false;

  const auto usable = [&](std::size_t i) -> bool {
    return std::isfinite(x[i]) && std::isfinite(y[i]) &&
           std::isfinite(forward(x[i]));
  };
  std::size_t count = 0;
  double sumY = 0.0;
  double minY = std::numeric_limits<double>::infinity();
  double maxY = -minY;
  for (std::size_t i = 0; i < n; ++i) {
    if (!usable(i))
      continue;
    sumY += y[i];
    minY = std::min(minY, y[i]);
    maxY = std::max(maxY, y[i]);
    ++count;
  }
  if (count < 2 || minY == maxY)
    return false;

  const double meanY = sumY / static_cast<double>(count);
  double sse = 0.0, sst = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    if (!usable(i))
      continue;
    const double residual = y[i] - forward(x[i]);
    sse += residual * residual;
    const double spread = y[i] - meanY;
    sst += spread * spread;
  }
  if (sst <= 0.0 || !std::isfinite(sse) || !std::isfinite(sst))
    return false;

  const double r2 = 1.0 - (sse / sst);
  if (!std::isfinite(r2))
    return false;
  result = r2;
  return true;
}

} // namespace calibfit
