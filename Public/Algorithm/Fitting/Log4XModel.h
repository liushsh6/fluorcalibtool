#ifndef LOG4XMODEL_H
#define LOG4XMODEL_H

#include "Interface/FitModel.h"  // 统一抽象基类，含 m_lowLin / m_highLin

namespace calib {

//  ▸ 对数-4PL   y = R + K / [ 1 + (e^{ln x – μ})^B ]
//    其中 μ = ln(EC50). 先对自变量取 ln，再走 4-PL。

class Log4XModel : public FitModel {
  double m_p[4]{0};  // K, μ(=lnA), B, R
 public:
  bool fit(const std::vector<double>& x,
           const std::vector<double>& y) override {
    if (x.size() != y.size() || x.size() < 4) return false;

    for (double xi : x)
      if (xi <= 0.0) return false;

    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    return mainlinefit4p(m_p, xc.data(), yc.data(),
                         static_cast<int>(xc.size()));
  }

  double predict(double x) const override {
    if (x <= 0.0) throw std::domain_error("x must be > 0 for ln(x)");

    return log4p(const_cast<double*>(m_p), 4, x);
  }

  double inverse(double y) const override {
    double x = 0;
    calcons_log4p_WithLinit(const_cast<double*>(m_p), &x, y, m_lowLin,
                            m_highLin);
    if (x <= 0.0)
      throw std::runtime_error("computed x <= 0, invalid for ln(x)");
    return x;
  }

  std::string serialise() const override {
    return std::string("LOG4X;") +
           detail::joinDoubles({m_p[0], m_p[1], m_p[2], m_p[3]});
  }
  bool deserialise(const std::string& s) override {
    if (s.find("LOG4X;") != 0) return false;
    auto v = detail::splitDoubles(s.substr(6));
    if (v.size() != 4) return false;
    std::copy(v.begin(), v.end(), m_p);
    return true;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "K=" << m_p[0]      // 上限
       << ", lnA=" << m_p[1]  // 拐点 lnA
       << ", B=" << m_p[2]    // 斜率
       << ", R=" << m_p[3];   // 下限
    return os.str();
  }
};

}  // namespace calib

#endif  // LOG4XMODEL_H
