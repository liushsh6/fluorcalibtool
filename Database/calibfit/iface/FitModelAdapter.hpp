#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "FittingEnumDef.hpp"
#include "ModelHolder.hpp"

namespace calibfit {

struct ProtoBuffer {
  std::array<uint8_t, calibfit::Limits::max_proto_bytes> data{};
  std::size_t size = 0;
  void clear() { size = 0; }
};

class FitModel {
public:
  explicit FitModel(calibfit::FittingAlgo algo);
  bool fit(const std::vector<double> &x, const std::vector<double> &y);
  double predict(double x) const;
  double inverse(double y) const;

  void setSearchRange(double lo, double hi);

  bool serialize(ProtoBuffer &out) const;
  bool deserialise(const ProtoBuffer &in);

  bool calculateDeviationR(const std::vector<double> &x,
                           const std::vector<double> &y, double &outR) const;

  std::string toString() const;

  calibfit::FittingAlgo algo() const { return m_algo; }
  size_t minPoints() const;
  size_t maxPoints() const;
  const std::string &lastError() const { return m_lastError; }

private:
  calibfit::FittingAlgo m_algo;
  calibfit::ModelHolder m_holder;
  std::string m_lastError;
};

std::shared_ptr<FitModel> create(calibfit::FittingAlgo algo);

} // namespace calibfit

typedef std::shared_ptr<calibfit::FitModel> FitModelPtr;
