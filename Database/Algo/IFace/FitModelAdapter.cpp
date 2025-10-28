#include "FitModelAdapter.hpp"

#include <algorithm>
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
