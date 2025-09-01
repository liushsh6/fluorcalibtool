#ifndef Logist4PModel_H
#define Logist4PModel_H

#include "Interface/FitModel.h"

namespace calib {

// 4. 逻辑斯蒂4参数  y = (a-d)/(1+(x/c)^b)+d
class Logist4PModel : public FitModel {
  bool m_forceR0 = false;
  std::array<double, 4> m_para{{}};  // a,c,b,d

 public:
  explicit Logist4PModel(bool forceR0 = false) : m_forceR0(forceR0) {}

  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    if (x.size() != y.size() || x.size() < 4) return false;
    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    bool ok = mainlinefit(m_para.data(), xc.data(), yc.data(),
                          static_cast<int>(xc.size()));
    if (m_forceR0) m_para[3] = 0;
    return ok;
  }
  double predict(double x) const override {
    return l4p(const_cast<double *>(m_para.data()), 4, x);
  }
  double inverse(double y) const override {
    if (m_forceR0) {
      double K = m_para[0], A = m_para[1], B = m_para[2];
      if (y <= 0 || y >= K) {
        // throw std::runtime_error("y out of range");
        return 0;
      }
      return A * std::pow(K / y - 1, 1.0 / B);
    }
    double x = 0;
    calcons_l4p_WithLinit(const_cast<double *>(m_para.data()), &x, y, m_lowLin,
                          m_highLin);
    return x;
  }

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x04) << m_para[0] << m_para[1] << m_para[2] << m_para[3];
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x04) return false;
    ds >> m_para[0] >> m_para[1] >> m_para[2] >> m_para[3];
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "a=" << m_para[0]     // 上平台 K
       << "\nc=" << m_para[1]   // EC50  A
       << "\nb=" << m_para[2]   // 斜率   B
       << "\nd=" << m_para[3];  // 下平台 R
    return os.str();
  }

  QString params() const override {
    QStringList list;
    list.reserve(int(m_para.size()));

    for (const auto &v : m_para) {
      list.append(QString::number(v, 'g', 6));
    }
    return list.join(QLatin1Char(','));
  }
};

}  // namespace calib

#endif  // Logist4PModel_H
