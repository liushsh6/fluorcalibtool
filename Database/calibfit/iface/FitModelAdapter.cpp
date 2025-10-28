#include "FitModelAdapter.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace calibfit {

FitModel::FitModel(calibfit::FittingAlgo algo, int polyDegree)
    : m_algo(algo), m_polyDegree(polyDegree) {
  m_holder.set_algo_type(algo);
}

bool FitModel::fit(const std::vector<double> &x, const std::vector<double> &y) {
  if (x.size() != y.size()) {
    return false;
  }
  return m_holder.fit(x.data(), y.data(), x.size());
}

double FitModel::predict(double x) const { return m_holder.forward(x); }

double FitModel::inverse(double y) const { return m_holder.inverse(y); }

void FitModel::setSearchRange(double lo, double hi) {
  if (lo >= hi) {
    throw std::invalid_argument("low >= high in setSearchRange");
  }
  m_holder.set_domain(lo, hi);
}

bool FitModel::serialize(ProtoBuffer &out) const {
  size_t outLen = m_holder.serialize(out.data.data(), out.data.size());
  if (outLen == 0)
    return false;
  out.size = outLen;
  return true;
}

bool FitModel::deserialise(const ProtoBuffer &in) {
  return m_holder.deserialize(in.data.data(), in.size);
}

bool FitModel::calculateDeviationR(const std::vector<double> &x,
                                   const std::vector<double> &y,
                                   double &outR) const {
  const std::size_t count = std::min(x.size(), y.size());
  if (count < 2)
    return false;

  struct Sample {
    double observed;
    double predicted;
  };

  std::vector<Sample> samples;
  samples.reserve(count);

  double sumY = 0.0;
  for (std::size_t i = 0; i < count; ++i) {
    const double xi = x[i];
    const double yi = y[i];
    if (!std::isfinite(xi) || !std::isfinite(yi))
      continue;
    const double yHat = predict(xi);
    if (!std::isfinite(yHat))
      continue;
    samples.push_back(Sample{yi, yHat});
    sumY += yi;
  }

  if (samples.size() < 2)
    return false;

  const double meanY = sumY / static_cast<double>(samples.size());
  double sse = 0.0;
  double sst = 0.0;

  for (const auto &sample : samples) {
    const double resid = sample.observed - sample.predicted;
    sse += resid * resid;

    const double dy = sample.observed - meanY;
    sst += dy * dy;
  }

  if (sst <= 0.0 || !std::isfinite(sse) || !std::isfinite(sst))
    return false;

  double r2 = 1.0 - (sse / sst);
  if (!std::isfinite(r2))
    return false;

  if (r2 < 0.0)
    r2 = 0.0;
  if (r2 > 1.0)
    r2 = 1.0;

  outR = std::sqrt(r2);
  return std::isfinite(outR);
}

std::string FitModel::toString() const {
  char buffer[1024];
  size_t len = m_holder.to_string(buffer, sizeof(buffer));
  if (len == 0) {
    return "Error: Unable to format model";
  }
  return std::string(buffer, len);
}

std::shared_ptr<FitModel> create(calibfit::FittingAlgo algo, int power) {
  return std::make_shared<FitModel>(algo, power);
}

} // namespace calibfit
