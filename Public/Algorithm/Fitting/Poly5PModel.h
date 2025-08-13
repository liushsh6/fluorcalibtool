#ifndef POLY5PMODEL_H
#define POLY5PMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 8. 多项式5点法  y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3
class Poly5PModel : public FitModel {
  std::array<double, 5> m_para{{}};
  double m_yMax = 0;

 public:
  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    const std::size_t n = x.size();
    if (n < 5 || n != y.size()) return false;

    // Algorithm expects concentration strictly increasing; copy data first.
    std::vector<double> c = x;
    std::vector<double> r = y;
    // Sort by concentration just in case.
    std::vector<std::size_t> idx(n);
    std::iota(idx.begin(), idx.end(), 0);
    std::sort(idx.begin(), idx.end(),
              [&](std::size_t i, std::size_t j) { return c[i] < c[j]; });
    std::vector<double> c_sorted(n), r_sorted(n);
    for (std::size_t i = 0; i < n; ++i) {
      c_sorted[i] = c[idx[i]];
      r_sorted[i] = r[idx[i]];
    }

    // Allocate contiguous buffers for legacy C API.
    std::vector<double> cons = c_sorted;
    std::vector<double> nums = r_sorted;
    std::array<double, 5> tmp{};

    if (!GetReferParasVal_Polynomial5p(tmp.data(), 4, cons.data(), nums.data(),
                                       static_cast<int>(n))) {
      return false;
    }

    // Re‑order to match poly5p() implementation.
    m_para[0] = tmp[3];  // cubic
    m_para[1] = tmp[2];  // quadratic
    m_para[2] = tmp[1];  // linear
    m_para[3] = tmp[0];  // constant
    m_para[4] = tmp[4];  // R0

    m_yMax = *std::max_element(nums.begin(), nums.end());
    return true;
  }

  double predict(double concentration) const override {
    double amp = 0.0;
    // The helper expects max‑amplitude to limit the bisection search.
    calNums_poly5p(const_cast<double *>(m_para.data()), concentration, &amp,
                   m_yMax);
    return amp;
  }

  double inverse(double amplitude) const override {
    return poly5p(const_cast<double *>(m_para.data()), 5, amplitude);
  }

  std::string toString() const override {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "a0=" << m_para[3]    // constant term
        << "\na1=" << m_para[2]  // linear term
        << "\na2=" << m_para[1]  // quadratic term
        << "\na3=" << m_para[0]  // cubic term
        << "\nR0=" << std::setprecision(2) << m_para[4];
    return oss.str();
  }

  QByteArray serialise() const override {
    QByteArray ba;
    QDataStream ds(&ba, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x08);
    ds << m_para[0] << m_para[1] << m_para[2] << m_para[3] << m_para[4];
    ds << m_yMax;

    return ba;
  }

  bool deserialise(QByteArray &in) override {
    if (in.size() < static_cast<int>((m_para.size() + 1) * sizeof(double)))
      return false;
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x08) return false;
    ds >> m_para[0] >> m_para[1] >> m_para[2] >> m_para[3] >> m_para[4];
    ds >> m_yMax;
    return ds.status() == QDataStream::Ok;
  }

  QString params() const override {
    QStringList list;
    list.reserve(int(m_para.size()) + 1);

    list.append(QString::number(m_yMax));
    for (const auto &v : m_para) {
      list.append(QString::number(v, 'g', 6));
    }
    return list.join(QLatin1Char(','));
  }
};

}  // namespace calib

#endif  // POLY5PMODEL_H
