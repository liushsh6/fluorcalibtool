#ifndef LOG5PMODEL_H
#define LOG5PMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 4. 5-PL  y = R + K / (1 + (x/A)^B)^C

class Log5PModel : public FitModel {
  double m_p[5]{0};

 public:
  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    if (x.size() != y.size() || x.size() < 5) return false;
    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    return mainlinefit5p(m_p, xc.data(), yc.data(),
                         static_cast<int>(xc.size()));
  }
  double predict(double x) const override {
    return log5p(const_cast<double *>(m_p), 5, x);
  }
  double inverse(double y) const override {
    double x = 0;
    calcons_log5p_WithLinit(const_cast<double *>(m_p), &x, y, m_lowLin,
                            m_highLin);
    return x;
  }
  std::string serialise() const override {
    return std::string("LOG5;") +
           detail::joinDoubles({m_p[0], m_p[1], m_p[2], m_p[3], m_p[4]});
  }
  bool deserialise(const std::string &s) override {
    if (s.find("LOG5;") != 0) return false;
    auto v = detail::splitDoubles(s.substr(5));
    if (v.size() != 5) return false;
    std::copy(v.begin(), v.end(), m_p);
    return true;
  }
  std::string toString() const override {
    std::ostringstream os;
    os << "K=" << m_p[0] << ",  A=" << m_p[1] << ",  B=" << m_p[2]
       << ",  C=" << m_p[3] << ",  R=" << m_p[4];
    return os.str();
  }
};

}  // namespace calib

#endif  // LOG5PMODEL_H
