#ifndef LOG5PMODEL_H
#define LOG5PMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 5.  逻辑斯蒂5参数  y = R + K / (1 +exp( -(A + Bln x + Cx))

class Log5PModel : public FitModel {
  // double m_p[5]{0};
  std::array<double, 5> m_p{0};

 public:
  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    if (x.size() != y.size() || x.size() < 5) return false;
    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    return mainlinefit5p(m_p.data(), xc.data(), yc.data(),
                         static_cast<int>(xc.size()));
  }
  double predict(double x) const override {
    return log5p(const_cast<double *>(m_p.data()), 5, x);
  }
  double inverse(double y) const override {
    double x = 0;
    calcons_log5p_WithLinit(const_cast<double *>(m_p.data()), &x, y, m_lowLin,
                            m_highLin);
    return x;
  }
  // std::string serialise() const override {
  //   return std::string("LOG5;") +
  //          detail::joinDoubles({m_p[0], m_p[1], m_p[2], m_p[3], m_p[4]});
  // }
  // bool deserialise(const std::string &s) override {
  //   if (s.find("LOG5;") != 0) return false;
  //   auto v = detail::splitDoubles(s.substr(5));
  //   if (v.size() != 5) return false;
  //   std::copy(v.begin(), v.end(), m_p);
  //   return true;
  // }
  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x05) << m_p[0] << m_p[1] << m_p[2] << m_p[3] << m_p[4];
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x05) return false;
    ds >> m_p[0] >> m_p[1] >> m_p[2] >> m_p[3] >> m_p[4];
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "K=" << m_p[0]     // 上平台 K
       << "\nA=" << m_p[1]   // EC50-样参数 A
       << "\nB=" << m_p[2]   // 斜率 B
       << "\nC=" << m_p[3]   // 不对称/曲率 C
       << "\nR=" << m_p[4];  // 下平台 R
    return os.str();
  }
};

}  // namespace calib

#endif  // LOG5PMODEL_H
