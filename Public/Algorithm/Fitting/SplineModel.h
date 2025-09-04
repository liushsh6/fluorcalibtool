#ifndef SPLINEMODEL_H
#define SPLINEMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 3. 样条  y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3
class SplineModel : public FitModel {
  std::vector<double> m_para;    // per‑segment 5 参数
  std::vector<double> m_xnodes;  // 原始 x
  std::vector<double> m_ynodes;  // 原始 y
 public:
  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    if (x.size() != y.size() || x.size() < 3) return false;
    int n = static_cast<int>(x.size());
    int seg = n - 1;
    std::vector<double> R(seg), a(seg), b(seg), c(seg);

    std::vector<double> xc(x.begin(), x.end());
    std::vector<double> yc(y.begin(), y.end());

    if (!GetReferParasVal_Spline(n, yc.data(), xc.data(), R.data(), a.data(),
                                 b.data(), c.data()))
      return false;

    m_para.resize(seg * 5);
    for (int i = 0; i < seg; ++i) {
      m_para[5 * i] = c[i];
      m_para[5 * i + 1] = b[i];
      m_para[5 * i + 2] = a[i];
      m_para[5 * i + 3] = R[i];
      m_para[5 * i + 4] = x[i];
    }
    m_xnodes = x;
    m_ynodes = y;
    return true;
  }
  double predict(double x) const override {
    if (m_para.empty() || m_xnodes.empty()) {
      // throw std::runtime_error("model not initialised");
      return 0;
    }
    PARA P{const_cast<double *>(m_para.data()),
           static_cast<int>(m_para.size())};
    double y = 0;
    calNums_spline(P, const_cast<double *>(m_xnodes.data()), x, &y);
    return y;
  }
  double inverse(double y) const override {
    if (m_para.empty() || m_xnodes.empty() || m_ynodes.empty()) {
      // throw std::runtime_error("model not initialised");
      return 0;
    }
    PARA P{const_cast<double *>(m_para.data()),
           static_cast<int>(m_para.size())};
    double x = 0;
    calcons_spline_WithLinit(P, const_cast<double *>(m_xnodes.data()),
                             const_cast<double *>(m_ynodes.data()), &x, y,
                             m_xnodes.back());
    return x;
  }

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x03) << m_para << m_xnodes << m_ynodes;
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x03) return false;
    ds >> m_para >> m_xnodes >> m_ynodes;
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    int seg = static_cast<int>(m_para.size()) / 5;
    for (int i = 0; i < seg; ++i) {
      if (i) os << "\n";
      os << "seg" << i << ": a=" << m_para[5 * i + 2]
         << ", b=" << m_para[5 * i + 1] << ", c=" << m_para[5 * i]
         << ", R=" << m_para[5 * i + 3] << ", x=" << m_para[5 * i + 4];
    }
    return os.str();
  }

  QString params() const override {
    auto toList = [](const auto &vec) {
      QStringList lst;
      lst.reserve(int(vec.size()));
      for (const auto &v : vec) lst.append(QString::number(v, 'g', 6));
      return lst;
    };

    const QString p = toList(m_para).join(QLatin1Char(','));
    const QString x = toList(m_xnodes).join(QLatin1Char(','));
    const QString y = toList(m_ynodes).join(QLatin1Char(','));

    QString out;
    out.reserve(p.size() + x.size() + y.size() + 2);
    out += p;
    out += QLatin1Char(',');
    out += x;
    out += QLatin1Char(',');
    out += y;
    return out;
  }
};

}  // namespace calib

#endif  // SPLINEMODEL_H
