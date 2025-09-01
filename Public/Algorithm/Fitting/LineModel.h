#ifndef LINEMODEL_H
#define LINEMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 1. 直线   y = k x + b
class LineModel : public FitModel {
  std::array<double, 2> m_para{{}};  // k,b

 public:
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
    if (std::fabs(m_para[0]) < 1e-15) {
      // throw std::runtime_error("Slope≈0");
      return 0;
    }
    return (y - m_para[1]) / m_para[0];
  }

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

#endif  // LINEMODEL_H
