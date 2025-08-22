#ifndef LOGIST3PMODEL_H
#define LOGIST3PMODEL_H

#include <Eigen/Dense>
#include <unsupported/Eigen/NonLinearOptimization>

#include "Interface/FitModel.h"

namespace calib {

// 9. 逻辑斯蒂3参数 y = a / (1 + b * exp(-c x))
class Logist3PModel : public FitModel {
 public:
  Logist3PModel() { m_p.setZero(); }

  bool fit(const std::vector<double>& x, const std::vector<double>& y) override;

  double predict(double x) const override;
  double inverse(double y) const override;

  std::string toString() const override;

  QByteArray serialise() const override {
    QByteArray arr;
    QDataStream out(&arr, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_4_8);
    out << quint8(0x09) << m_p[0] << m_p[1] << m_p[2];
    return arr;
  }

  bool deserialise(QByteArray& in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x09) return false;
    ds >> m_p[0] >> m_p[1] >> m_p[2];
    return ds.status() == QDataStream::Ok;
  }

  QString params() const override {
    QStringList list;
    list.reserve(int(m_p.size()));

    for (const auto& v : m_p) {
      list.append(QString::number(v, 'g', 6));
    }
    return list.join(QLatin1Char(','));
  }

 private:
  // 拟合参数
  Eigen::Vector3d m_p;  // [a, b, c]
  // 训练数据（仅拟合阶段使用）
  std::vector<double> m_x, m_y;
};

}  // namespace calib

#endif  // LOGIST3PMODEL_H
