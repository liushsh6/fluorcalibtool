#include "HillModel.h"

namespace calib {

// 线性回归：v = k*u + b （返回 {k,b}）
static inline std::pair<double, double> linreg(const std::vector<double>& u,
                                               const std::vector<double>& v) {
  const int n = (int)u.size();
  double Su = 0, Sv = 0, Suu = 0, Suv = 0;
  for (int i = 0; i < n; ++i) {
    Su += u[i];
    Sv += v[i];
    Suu += u[i] * u[i];
    Suv += u[i] * v[i];
  }
  const double N = (double)n;
  const double D = N * Suu - Su * Su;
  if (std::fabs(D) < 1e-15)
    return {std::numeric_limits<double>::quiet_NaN(),
            std::numeric_limits<double>::quiet_NaN()};
  const double k = (N * Suv - Su * Sv) / D;
  const double b = (Sv - k * Su) / N;
  return {k, b};
}

Eigen::VectorXd HillModel::guess(const std::vector<double>& x,
                                 const std::vector<double>& y) {
  const int n = (int)x.size();
  // a0：用 y 的 90 分位，避免异常点
  std::vector<double> ys = y;
  std::nth_element(ys.begin(), ys.begin() + std::min(n - 1, (int)(0.9 * n)),
                   ys.end());
  double a0 = std::max(1e-12, ys[std::min(n - 1, (int)(0.9 * n))]);

  // 在 y 介于 (0, a0) 的点上做 logit 线性化： ln(y/(a0-y)) = b ln x + k
  std::vector<double> u, v;
  u.reserve(n);
  v.reserve(n);
  for (int i = 0; i < n; ++i) {
    const double xi = x[i], yi = y[i];
    if (xi > 0.0 && yi > 0.0 && yi < a0 * (1.0 - 1e-9)) {
      u.push_back(std::log(xi));
      v.push_back(std::log(yi / (a0 - yi)));
    }
  }
  double b0 = 1.0, c0 = 1.0;
  if ((int)u.size() >= 2) {
    auto kv = linreg(u, v);
    if (std::isfinite(kv.first) && std::isfinite(kv.second)) {
      b0 = std::max(0.1, kv.first);
      c0 = std::exp(-kv.second / b0);
    }
  } else {
    // c0：找 y 最接近 a/2 的 x；否则取 x 中位
    const double ymid = 0.5 * a0;
    double best = 1e300;
    int mid = 0;
    for (int i = 0; i < n; ++i) {
      double d = std::abs(y[i] - ymid);
      if (d < best) {
        best = d;
        mid = i;
      }
    }
    c0 = std::max(1e-6, x[mid] > 0 ? x[mid] : 1.0);
    b0 = 1.0;
  }

  // ...求得 a0,b0,c0 ...
  Eigen::VectorXd p(3);
  p << std::log(a0), std::log(b0), std::log(c0);
  return p;
}

bool HillModel::fit(const std::vector<double>& x,
                    const std::vector<double>& y) {
  if (x.size() != y.size() || x.size() < 3) return false;

  // 初值
  Eigen::VectorXd p = guess(x, y);

  // LM + 数值雅可比
  Functor fun(x, y);
  Eigen::NumericalDiff<Functor> num(fun);
  Eigen::LevenbergMarquardt<Eigen::NumericalDiff<Functor>, double> lm(num);
  lm.parameters.maxfev = 400;
  lm.parameters.xtol = 1e-12;
  lm.parameters.ftol = 1e-12;
  lm.parameters.gtol = 1e-12;

  auto status = lm.minimize(p);
  (void)status;

  // 写回真实参数
  m_para[0] = std::exp(p[0]);  // a
  m_para[1] = std::exp(p[1]);  // b
  m_para[2] = std::exp(p[2]);  // c

  m_fitted = std::isfinite(m_para[0]) && std::isfinite(m_para[1]) &&
             std::isfinite(m_para[2]) && m_para[0] > 0 && m_para[1] > 0 &&
             m_para[2] > 0;
  return m_fitted;
}

double HillModel::predict(double x) const {
  if (!m_fitted) return std::numeric_limits<double>::quiet_NaN();
  if (x <= 0.0) return 0.0;
  const double a = m_para[0], b = m_para[1], c = m_para[2];
  const double xb = std::exp(b * std::log(x));
  const double cb = std::exp(b * std::log(c));
  return (a * xb) / (cb + xb);
}

double HillModel::inverse(double y) const {
  if (!m_fitted) return std::numeric_limits<double>::quiet_NaN();
  const double a = m_para[0], b = m_para[1], c = m_para[2];

  if (y <= 0.0) return m_lowLin;
  if (y >= a) return m_highLin;

  const double ratio = y / (a - y);
  if (ratio <= 0.0) return m_lowLin;

  double x = c * std::pow(ratio, 1.0 / b);
  if (!std::isfinite(x)) return std::numeric_limits<double>::quiet_NaN();
  if (x < m_lowLin) x = m_lowLin;
  if (x > m_highLin) x = m_highLin;
  return x;
}

/* ===== 序列化 / 反序列化 / 文本（与 LineModel 风格一致） ===== */

QByteArray HillModel::serialise() const {
  QByteArray out;
  QDataStream ds(&out, QIODevice::WriteOnly);
  ds.setVersion(QDataStream::Qt_4_8);
  ds << quint8(0x14) << m_para[0] << m_para[1] << m_para[2];
  return out;
}

bool HillModel::deserialise(QByteArray& in) {
  QDataStream ds(&in, QIODevice::ReadOnly);
  ds.setVersion(QDataStream::Qt_4_8);
  quint8 tag = 0;
  ds >> tag;
  if (tag != 0x14) return false;
  ds >> m_para[0] >> m_para[1] >> m_para[2];
  if (ds.status() != QDataStream::Ok) return false;
  m_fitted = std::isfinite(m_para[0]) && std::isfinite(m_para[1]) &&
             std::isfinite(m_para[2]) && m_para[0] > 0 && m_para[1] > 0 &&
             m_para[2] > 0;
  return m_fitted;
}

std::string HillModel::toString() const {
  std::ostringstream os;
  os << "a=" << m_para[0] << "\nb=" << m_para[1] << "\nc=" << m_para[2];
  return os.str();
}

QString HillModel::params() const {
  QStringList list;
  list.reserve(3);
  list << QString::number(m_para[0], 'g', 6)
       << QString::number(m_para[1], 'g', 6)
       << QString::number(m_para[2], 'g', 6);
  return list.join(QLatin1Char(','));
}

}  // namespace calib
