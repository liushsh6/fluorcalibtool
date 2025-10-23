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

#include "Database/Algo/Alg/Scale.h"

namespace calib {

class FitModel {
 public:
  virtual ~FitModel() = default;

  // 拟合、正算、反算
  virtual bool fit(const std::vector<double> &x,
                   const std::vector<double> &y) = 0;  // learn params
  virtual double predict(double x) const = 0;          // x → y
  virtual double inverse(double y) const = 0;          // y → x

  void setSearchRange(double lo, double hi) {
    if (lo >= hi) throw std::invalid_argument("low >= high in setSearchRange");
    m_lowLin = lo;
    m_highLin = hi;
  }

  // 可读字符
  virtual std::string toString() const = 0;

  // 序列化 params <-> QByteArray
  virtual QByteArray serialise() const = 0;
  virtual bool deserialise(QByteArray &in) = 0;

  // 参数字符串
  virtual QString params() const = 0;

 protected:
  // 线性范围
  double m_lowLin = 0.0;
  double m_highLin = 1e6;
};
}  // namespace calib

typedef QSharedPointer<calib::FitModel> FitModelPtr;

#endif  // FITMODEL_H
