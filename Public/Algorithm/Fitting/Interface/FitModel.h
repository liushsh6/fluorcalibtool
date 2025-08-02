#ifndef FITMODEL_H
#define FITMODEL_H

#include <QByteArray>
#include <QDataStream>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../Alg/Scale.h"

namespace calib {

#if 0
namespace detail {
inline std::vector<double> splitDoubles(const std::string &csv) {
  std::vector<double> v;
  std::stringstream ss(csv);
  std::string tok;
  while (std::getline(ss, tok, ',')) v.push_back(std::stod(tok));
  return v;
}
inline std::string joinDoubles(const std::vector<double> &v) {
  std::ostringstream os;
  os << std::setprecision(15);
  for (size_t i = 0; i < v.size(); ++i) {
    if (i) os << ',';
    os << v[i];
  }
  return os.str();
}
// 整数版本，避免 index→double→index 的精度损失与多余小数
inline std::vector<int> splitInts(const std::string &csv) {
  std::vector<int> v;
  std::stringstream ss(csv);
  std::string tok;
  while (std::getline(ss, tok, ',')) v.push_back(std::stoi(tok));
  return v;
}
inline std::string joinInts(const std::vector<int> &v) {
  std::ostringstream os;
  for (size_t i = 0; i < v.size(); ++i) {
    if (i) os << ',';
    os << v[i];
  }
  return os.str();
}
}  // namespace detail

#endif

class FitModel {
 public:
  virtual ~FitModel() = default;

  virtual bool fit(const std::vector<double> &x,
                   const std::vector<double> &y) = 0;  // learn params
  virtual double predict(double x) const = 0;          // x → y
  virtual double inverse(double y) const = 0;          // y → x

  void setSearchRange(double lo, double hi) {
    if (lo >= hi) throw std::invalid_argument("low >= high in setSearchRange");
    m_lowLin = lo;
    m_highLin = hi;
  }

  // virtual std::string serialise() const = 0;           // params → string
  // virtual bool deserialise(const std::string &s) = 0;  // string → params
  virtual std::string toString() const = 0;  // human‑readable

  virtual QByteArray serialise() const = 0;      // params → QByteArray
  virtual bool deserialise(QByteArray &in) = 0;  // QByteArray → params
  // virtual QString toString() const = 0;               // 人可读

 protected:
  // default search interval for y→x inversion
  double m_lowLin = 0.0;
  double m_highLin = 1e6;
};
}  // namespace calib

#endif  // FITMODEL_H
