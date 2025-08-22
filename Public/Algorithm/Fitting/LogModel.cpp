#include "LogModel.h"

namespace calib {
bool LogModel::fit(const std::vector<double>& x, const std::vector<double>& y) {
  const std::size_t n = x.size();
  if (n != y.size() || n < 2) return false;

  // 需要 x > 0
  for (double xi : x)
    if (!(xi > 0.0)) return false;

  // 线性回归：z = ln(x)
  double Sz = 0.0, Sy = 0.0, Szz = 0.0, Szy = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const double z = std::log(x[i]);
    Sz += z;
    Sy += y[i];
    Szz += z * z;
    Szy += z * y[i];
  }
  const double N = static_cast<double>(n);
  const double D = N * Szz - Sz * Sz;
  if (std::fabs(D) < 1e-15) return false;  // 奇异

  const double b = (N * Szy - Sz * Sy) / D;
  const double a = (Sy - b * Sz) / N;

  m_para[0] = a;
  m_para[1] = b;
  return std::isfinite(a) && std::isfinite(b);
}

double LogModel::predict(double x) const {
  if (!(x > 0.0)) return std::numeric_limits<double>::quiet_NaN();
  return m_para[0] + m_para[1] * std::log(x);
}

double LogModel::inverse(double y) const {
  // x = exp((y - a)/b)
  if (std::fabs(m_para[1]) < 1e-15)
    return std::numeric_limits<double>::quiet_NaN();
  double x = std::exp((y - m_para[0]) / m_para[1]);
  // 如果设置了线性范围就夹取
  if (std::isfinite(m_lowLin) && std::isfinite(m_highLin)) {
    if (x < m_lowLin) x = m_lowLin;
    if (x > m_highLin) x = m_highLin;
  }
  return x;
}

}  // namespace calib
