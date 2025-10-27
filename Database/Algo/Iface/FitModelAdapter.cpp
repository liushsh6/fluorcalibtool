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
  uint8_t buf[fitting::Limits::max_proto_bytes];
  size_t outLen = m_holder.serialize(buf, sizeof(buf));

  out.size = outLen;
  memcpy(out.data.data(), buf, out.size);

  return true;
}

bool FitModel::deserialise(const ProtoBuffer &in) {
  uint8_t buf[fitting::Limits::max_proto_bytes];
  if (in.size > sizeof(buf)) {
    return false;
  }
  memcpy(buf, in.data.data(), in.size);
  if (!m_holder.deserialize(buf, in.size)) {
    return false;
  }

  return true;
}

std::string FitModel::toString() const {
  char buffer[1024];
  size_t len = m_holder.to_string(buffer, sizeof(buffer));
  if (len == 0) {
    return "Error: Unable to format model";
  }
  return std::string(buffer, len);
}

std::shared_ptr<FitModel> create(calib::FiitingAlgo algo, int power) {
  return std::make_shared<FitModel>(algo, power);
}

} // namespace calib
