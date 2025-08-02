#ifndef EXP5PMODEL_H
#define EXP5PMODEL_H

#include "Interface/FitModel.h"

namespace calib {

/*
 * 6. 逻辑斯蒂5参数（多项式法）
 *
 * 数学形式
 *   y = e + a · exp( b·ln x + c·(ln x)² + d·(ln x)³ )
 *
 * 参数与 m_p 数组一一对应
 *   m_p[0] = a0   // 指数项幅度
 *   m_p[1] = a1   // ln x 一次项系数
 *   m_p[2] = a2   // ln x 二次项系数
 *   m_p[3] = a3   // ln x 三次项系数
 *   m_p[4] = a4   // 常数基线
 *
 * ⚠️ 注意：此定义与常见“双指数 5-P”
 *     y = b0 + b1·e^{b2·x} + b3·e^{b4·x}
 *   并不相同，请勿混淆。
 */
class Exp5PModel : public FitModel {
  // double m_p[5]{0};
  std::array<double, 5> m_p{{}};

 public:
  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    int n = static_cast<int>(x.size());
    if (n != static_cast<int>(y.size()) || n < 5) return false;
    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    return GetReferParasVal_Exponential5p(m_p.data(), 4, xc.data(), yc.data(),
                                          n);
  }
  double predict(double x) const override {
    return exp5p(const_cast<double *>(m_p.data()), 5, x);
  }
  double inverse(double y) const override {
    double x = 0;
    calcons_exp5p_WithLinit(const_cast<double *>(m_p.data()), &x, y, m_lowLin,
                            m_highLin);
    return x;
  }
  // std::string serialise() const override {
  //   return std::string("EXP5;") +
  //          detail::joinDoubles({m_p[0], m_p[1], m_p[2], m_p[3], m_p[4]});
  // }
  // bool deserialise(const std::string &s) override {
  //   if (s.find("EXP5;") != 0) return false;
  //   auto v = detail::splitDoubles(s.substr(5));
  //   if (v.size() != 5) return false;
  //   std::copy(v.begin(), v.end(), m_p);
  //   return true;
  // }

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x06) << m_p[0] << m_p[1] << m_p[2] << m_p[3] << m_p[4];
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x06) return false;
    ds >> m_p[0] >> m_p[1] >> m_p[2] >> m_p[3] >> m_p[4];
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "a=" << m_p[0] << "\nb=" << m_p[1] << "\nc=" << m_p[2]
       << "\nd=" << m_p[3] << "\ne=" << m_p[4];
    return os.str();
  }
};

}  // namespace calib

#endif  // EXP5PMODEL_H
