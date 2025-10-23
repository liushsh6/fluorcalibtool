#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "FittingEnumDef.hpp"
#include "ModelFactory.hpp"

namespace calib {

struct ProtoBuffer {
  std::array<uint8_t, fitting::Limits::max_proto_bytes> data{};
  std::size_t size = 0;

  void clear() { size = 0; }
};

class FitModel {
public:
  FitModel(calib::FiitingAlgo algo, int polyDegree = 3);

  bool fit(const double *x, const double *y, std::size_t n);
  bool fit(const std::vector<double> &x, const std::vector<double> &y);
  double predict(double x) const;
  double inverse(double y) const;

  void setSearchRange(double lo, double hi);

  bool serialize(ProtoBuffer &out) const;
  bool deserialise(const ProtoBuffer &in);

  std::string toString() const;

  calib::FiitingAlgo algo() const { return m_algo; }
  int polyDegree() const { return m_polyDegree; }

private:
  void applySearchRange();

private:
  calib::FiitingAlgo m_algo;
  int m_polyDegree;
  fitting::ModelVariant m_model;
  bool m_hasRange = false;
  double m_low = 0.0;
  double m_high = 0.0;
};

std::shared_ptr<FitModel> create(calib::FiitingAlgo algo, int power = 3);

} // namespace calib

typedef std::shared_ptr<calib::FitModel> FitModelPtr;
