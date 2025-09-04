#ifndef LOGMODEL_H
#define LOGMODEL_H

#include "Interface/FitModel.h"
namespace calib {

// 11. 对数拟合  y = a + b * ln(x)
class LogModel : public FitModel {
  std::array<double, 2> m_para{{}};  // a,b

 public:
  bool fit(const std::vector<double>& x, const std::vector<double>& y) override;

  double predict(double x) const override;
  double inverse(double y) const override;

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x0b) << m_para[0] << m_para[1];
    return out;
  }

  bool deserialise(QByteArray& in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag = 0;
    ds >> tag;
    if (tag != 0x0b) return false;

    ds >> m_para[0] >> m_para[1];
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    os << "a=" << m_para[0] << "\nb=" << m_para[1];
    return os.str();
  }

  QString params() const override {
    QStringList list;
    list.reserve(2);
    list << QString::number(m_para[0], 'g', 6)
         << QString::number(m_para[1], 'g', 6);
    return list.join(QLatin1Char(','));
  }
};

}  // namespace calib

#endif  // LOGMODEL_H
