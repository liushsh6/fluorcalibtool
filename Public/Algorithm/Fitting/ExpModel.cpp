#include "ExpModel.h"

namespace calib {

bool ExpModel::fit(const std::vector<double>& x, const std::vector<double>& y) {
  const std::size_t n = x.size();
  if (n != y.size() || n < 2) return false;

  // 仅使用 y>0 的点进行对数线性化
  double Sx = 0.0, Sy = 0.0, Sxx = 0.0, Sxy = 0.0;
  std::size_t m = 0;
  for (std::size_t i = 0; i < n; ++i) {
    if (y[i] > 0.0) {
      const double xi = x[i];
      const double li = std::log(y[i]);  // ln y
      Sx += xi;
      Sy += li;
      Sxx += xi * xi;
      Sxy += xi * li;
      ++m;
    }
  }
  if (m < 2) return false;

  const double M = static_cast<double>(m);
  const double D = M * Sxx - Sx * Sx;
  if (std::fabs(D) < 1e-15) return false;  // 奇异

  const double b = (M * Sxy - Sx * Sy) / D;  // 斜率
  const double lnA = (Sy - b * Sx) / M;      // 截距
  const double a = std::exp(lnA);

  if (!std::isfinite(a) || !std::isfinite(b) || a <= 0.0) return false;

  m_para[0] = a;
  m_para[1] = b;
  return true;
}

double ExpModel::predict(double x) const {
  return m_para[0] * std::exp(m_para[1] * x);
}

double ExpModel::inverse(double y) const {
  // x = (ln(y/a)) / b
  if (y <= 0.0 || m_para[0] <= 0.0 || std::fabs(m_para[1]) < 1e-15)
    return std::numeric_limits<double>::quiet_NaN();
  double x = std::log(y / m_para[0]) / m_para[1];
  // 夹到用户设定的搜索区间（如有）
  if (x < m_lowLin) x = m_lowLin;
  if (x > m_highLin) x = m_highLin;
  return x;
}

}  // namespace calib
