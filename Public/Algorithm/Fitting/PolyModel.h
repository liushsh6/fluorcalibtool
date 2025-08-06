#ifndef POLYMODEL_H
#define POLYMODEL_H

#include "Interface/FitModel.h"

namespace calib {}

namespace calib {

// 2. 多项式  y = Σ a_i x^i
class PolyModel : public FitModel {
  int m_degree;
  std::vector<double> m_para;  // a0..an
 public:
  explicit PolyModel(int degree = 3) : m_degree(degree) {
    if (degree < 0) throw std::invalid_argument("degree < 0");

    m_para.resize(degree + 1, 0);
  }

  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    int m = static_cast<int>(m_para.size());
    if (x.size() != y.size() || x.size() < static_cast<size_t>(m)) return false;
    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    return GetReferParasVal_Poly(m_para.data(), m, xc.data(), yc.data(),
                                 static_cast<int>(xc.size()));
  }
  double predict(double x) const override {
    double y = 0, powx = 1;
    for (double a : m_para) {
      y += a * powx;
      powx *= x;
    }
    return y;
  }
  double inverse(double y) const override {
    PARA P{const_cast<double *>(m_para.data()),
           static_cast<int>(m_para.size())};
    double x = 0;
    calcons_poly_WithLinit(P, &x, y, m_lowLin, m_highLin);
    return x;
  }
  // std::string serialise() const override {
  //   std::ostringstream os;
  //   os << "POLY:" << m_para.size() - 1 << ';' << detail::joinDoubles(m_para);
  //   return os.str();
  // }
  // bool deserialise(const std::string &s) override {
  //   if (s.find("POLY:") != 0) return false;
  //   auto semi = s.find(';');
  //   if (semi == std::string::npos) return false;
  //   int deg = std::stoi(s.substr(5, semi - 5));
  //   if (deg < 0) return false;
  //   auto v = detail::splitDoubles(s.substr(semi + 1));
  //   if (static_cast<int>(v.size()) != deg + 1) return false;
  //   m_para = std::move(v);
  //   return true;
  // }

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x02) << m_para << m_degree;
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x02) return false;
    ds >> m_para >> m_degree;
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "n=" << m_degree << "\n";
    for (size_t i = 0; i < m_para.size(); ++i) {
      if (i) os << "\n";
      os << "a" << i << '=' << m_para[i];
    }
    return os.str();
  }
};

}  // namespace calib

#endif  // POLYMODEL_H
