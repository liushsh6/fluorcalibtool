#include "FitModelAdapter.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace calib {

namespace {

std::string modelToString(const fitting::ICalibModel &model) {
  char buf[1024]{};
  if (!model.to_chars(buf, sizeof(buf))) {
    return {};
  }
  return std::string(buf);
}

bool serializeToBuffer(const fitting::ICalibModel &model, ProtoBuffer &buf) {
  size_t outLen = 0;
  if (!model.serialize(buf.data.data(), buf.data.size(), &outLen)) {
    buf.clear();
    return false;
  }
  buf.size = outLen;
  return true;
}

bool deserializeFromBuffer(fitting::ICalibModel &model,
                           const ProtoBuffer &buf) {
  return model.deserialize(buf.data.data(), buf.size);
}

} // namespace

FitModel::FitModel(calib::FiitingAlgo algo, int polyDegree)
    : m_algo(algo), m_polyDegree(polyDegree),
      m_model(fitting::create_model(algo, polyDegree)) {}

bool FitModel::fit(const double *x, const double *y, std::size_t n) {
  if (!x || !y || n == 0)
    return false;
  bool ok = fitting::visit_model(m_model,
                                 [&](auto &impl) { return impl.fit(x, y, n); });
  if (ok)
    applySearchRange();
  return ok;
}

bool FitModel::fit(const std::vector<double> &x, const std::vector<double> &y) {
  if (x.size() != y.size())
    return false;
  return fit(x.data(), y.data(), x.size());
}

double FitModel::predict(double x) const {
  return fitting::visit_model(
      m_model, [&](const auto &impl) { return impl.forward(x); });
}

double FitModel::inverse(double y) const {
  return fitting::visit_model(
      m_model, [&](const auto &impl) { return impl.inverse(y); });
}

void FitModel::setSearchRange(double lo, double hi) {
  if (lo >= hi)
    throw std::invalid_argument("low >= high in setSearchRange");
  m_hasRange = true;
  m_low = lo;
  m_high = hi;
  applySearchRange();
}

bool FitModel::serialize(ProtoBuffer &out) const {
  bool ok = fitting::visit_model(
      m_model, [&](const auto &impl) { return serializeToBuffer(impl, out); });
  if (!ok)
    out.clear();
  return ok;
}

bool FitModel::deserialise(const ProtoBuffer &in) {
  bool ok = fitting::visit_model(
      m_model, [&](auto &impl) { return deserializeFromBuffer(impl, in); });
  if (ok)
    applySearchRange();
  return ok;
}

std::string FitModel::toString() const {
  return fitting::visit_model(
      m_model, [&](const auto &impl) { return modelToString(impl); });
}

void FitModel::applySearchRange() {
  if (!m_hasRange)
    return;
  fitting::visit_model(m_model,
                       [&](auto &impl) { impl.set_domain(m_low, m_high); });
}

std::shared_ptr<FitModel> create(calib::FiitingAlgo algo, int power) {
  return std::make_shared<FitModel>(algo, power);
}

} // namespace calib
