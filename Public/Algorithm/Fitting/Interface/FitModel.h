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

  virtual std::string toString() const = 0;  // human‑readable

  virtual QByteArray serialise() const = 0;      // params → QByteArray
  virtual bool deserialise(QByteArray &in) = 0;  // QByteArray → params
  // virtual QString toString() const = 0;               // 人可读

 protected:
  // 线性范围
  double m_lowLin = 0.0;
  double m_highLin = 1e6;

  // // 参数
  // std::vector<double> m_para;
  // std::vector<std::string> m_paraStr;
};
}  // namespace calib

#endif  // FITMODEL_H
