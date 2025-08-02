#ifndef LOG4PMODEL_H
#define LOG4PMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 4. 逻辑斯蒂4参数  y = (a-d)/(1+(x/c)^b)+d

class Log4PModel : public FitModel {
  // double m_p[4]{0};
  std::array<double, 4> m_p{0};
  bool m_forceR0 = false;

 public:
  explicit Log4PModel(bool forceR0 = false) : m_forceR0(forceR0) {}

  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    if (x.size() != y.size() || x.size() < 4) return false;
    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    bool ok = mainlinefit(m_p.data(), xc.data(), yc.data(),
                          static_cast<int>(xc.size()));
    if (m_forceR0) m_p[3] = 0;
    return ok;
  }
  double predict(double x) const override {
    return l4p(const_cast<double *>(m_p.data()), 4, x);
  }
  double inverse(double y) const override {
    if (m_forceR0) {
      double K = m_p[0], A = m_p[1], B = m_p[2];
      if (y <= 0 || y >= K) throw std::runtime_error("y out of range");
      return A * std::pow(K / y - 1, 1.0 / B);
    }
    double x = 0;
    calcons_l4p_WithLinit(const_cast<double *>(m_p.data()), &x, y, m_lowLin,
                          m_highLin);
    return x;
  }
  // std::string serialise() const override {
  //   std::string tag = m_forceR0 ? "LOG3" : "LOG4";
  //   return tag + ';' + detail::joinDoubles({m_p[0], m_p[1], m_p[2], m_p[3]});
  // }
  // bool deserialise(const std::string &s) override {
  //   bool is3 = s.find("LOG3;") == 0, is4 = s.find("LOG4;") == 0;
  //   if (!is3 && !is4) return false;
  //   auto v = detail::splitDoubles(s.substr(5));
  //   if (v.size() != 4) return false;
  //   std::copy(v.begin(), v.end(), m_p);
  //   m_forceR0 = is3;
  //   return true;
  // }

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x04) << m_p[0] << m_p[1] << m_p[2] << m_p[3];
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x04) return false;
    ds >> m_p[0] >> m_p[1] >> m_p[2] >> m_p[3];
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "a=" << m_p[0]     // 上平台 K
       << "\nc=" << m_p[1]   // EC50  A
       << "\nb=" << m_p[2]   // 斜率   B
       << "\nd=" << m_p[3];  // 下平台 R
    return os.str();
  }
};

}  // namespace calib

#endif  // LOG4PMODEL_H
