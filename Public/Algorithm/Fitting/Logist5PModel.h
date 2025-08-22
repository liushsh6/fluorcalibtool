#ifndef Logist5PModel_H
#define Logist5PModel_H

#include "Interface/FitModel.h"

namespace calib {

// 5.  逻辑斯蒂5参数  y = R + K / (1 +exp( -(A + Bln x + Cx))
class Logist5PModel : public FitModel {
  std::array<double, 5> m_para{{}};  // K A B C R

 public:
  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    if (x.size() != y.size() || x.size() < 5) return false;
    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());
    return mainlinefit5p(m_para.data(), xc.data(), yc.data(),
                         static_cast<int>(xc.size()));
  }
  double predict(double x) const override {
    return log5p(const_cast<double *>(m_para.data()), 5, x);
  }
  double inverse(double y) const override {
    double x = 0;
    calcons_log5p_WithLinit(const_cast<double *>(m_para.data()), &x, y,
                            m_lowLin, m_highLin);
    return x;
  }

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x05) << m_para[0] << m_para[1] << m_para[2] << m_para[3]
       << m_para[4];
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x05) return false;
    ds >> m_para[0] >> m_para[1] >> m_para[2] >> m_para[3] >> m_para[4];
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "K=" << m_para[0]     // 上平台 K
       << "\nA=" << m_para[1]   // EC50-样参数 A
       << "\nB=" << m_para[2]   // 斜率 B
       << "\nC=" << m_para[3]   // 不对称/曲率 C
       << "\nR=" << m_para[4];  // 下平台 R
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

#endif  // Logist5PModel_H
