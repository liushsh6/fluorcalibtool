#ifndef LINEMODEL_H
#define LINEMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 1. 直线   y = k x + b

class LineModel : public FitModel {
  // double m_p[2]{0, 0};  // k, b
  std::array<double, 2> m_para{0};  // k,b
 public:
  LineModel() {
    // m_para.resize(2, 0);
    // m_paraStr = {"k", "b"};
  }

  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    if (x.size() != y.size() || x.size() < 2) return false;
    // legacy C 接口需要 double* ，copy 一份确保只读
    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    return linefit(m_para.data(), xc.data(), yc.data(),
                   static_cast<int>(xc.size()));
  }
  double predict(double x) const override { return m_para[0] * x + m_para[1]; }
  double inverse(double y) const override {
    // if (std::fabs(m_para[0]) < 1e-15) throw std::runtime_error("Slope≈0");
    return (y - m_para[1]) / m_para[0];
  }
  // std::string serialise() const override {
  //   return std::string("LINE;") + detail::joinDoubles({m_p[0], m_p[1]});
  // }
  // bool deserialise(const std::string &s) override {
  //   if (s.find("LINE;") != 0) return false;
  //   auto v = detail::splitDoubles(s.substr(5));
  //   if (v.size() != 2) return false;
  //   m_p[0] = v[0];
  //   m_p[1] = v[1];
  //   return true;
  // }

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x01) << m_para[0] << m_para[1];
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x01) return false;
    ds >> m_para[0] >> m_para[1];
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "k=" << m_para[0] << "\nb=" << m_para[1];
    return os.str();
  }
};

}  // namespace calib

#endif  // LINEMODEL_H
