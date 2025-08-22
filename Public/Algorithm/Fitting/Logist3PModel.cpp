#include "Logist3PModel.h"

namespace calib {
bool Logist3PModel::fit(const std::vector<double>& x,
                        const std::vector<double>& y) {
  const int n = static_cast<int>(x.size());
  if (n != static_cast<int>(y.size()) || n < 3) return false;

  // 保存样本
  m_x = x;
  m_y = y;

  // ① 初值：a 取 y 的最大值稍微抬高；(ln(a/y - 1)) ~ ln b - c x
  const double ymax = *std::max_element(y.begin(), y.end());
  double a0 = std::max(ymax * 1.05, ymax + 1e-6);  // 避免等于 ymax
  // 构造可用点做线性回归
  std::vector<double> lx, ly;
  lx.reserve(n);
  ly.reserve(n);
  for (int i = 0; i < n; ++i) {
    double t = a0 / y[i] - 1.0;  // = b e^{-c x}
    if (std::isfinite(t) && t > 0.0) {
      lx.push_back(x[i]);
      ly.push_back(std::log(t));  // ln(a/y - 1) = ln b - c x
    }
  }
  double b0 = 1.0, c0 = 1.0;
  if (lx.size() >= 2) {
    // 简单线性回归 ly = d0 + d1 * (-x) => slope ≈ -c
    double Sx = 0, Sy = 0, Sxx = 0, Sxy = 0;
    const int m = static_cast<int>(lx.size());
    for (int i = 0; i < m; ++i) {
      Sx += lx[i];
      Sy += ly[i];
      Sxx += lx[i] * lx[i];
      Sxy += lx[i] * ly[i];
    }
    const double denom = (m * Sxx - Sx * Sx);
    double slope = (denom != 0) ? (m * Sxy - Sx * Sy) / denom : -1.0;
    double intercept = (Sy - slope * Sx) / m;
    c0 = std::max(1e-6, -slope);
    b0 = std::exp(intercept);
  }

  Eigen::Vector3d p(a0, b0, c0);

  // ② LM 拟合
  struct Functor {
    using Scalar = double;
    int m_inputs, m_values;
    const std::vector<double>*xx, *yy;
    Functor(int inputs, int values, const std::vector<double>* x,
            const std::vector<double>* y)
        : m_inputs(inputs), m_values(values), xx(x), yy(y) {}
    int inputs() const { return m_inputs; }
    int values() const { return m_values; }

    // 残差 r_i = y_i - f(x_i; p)
    int operator()(const Eigen::VectorXd& param, Eigen::VectorXd& fvec) const {
      const double a = param[0], b = param[1], c = param[2];
      for (int i = 0; i < m_values; ++i) {
        const double xi = (*xx)[i];
        const double yi = (*yy)[i];
        const double ex = std::exp(-c * xi);
        const double fi = a / (1.0 + b * ex);
        fvec[i] = yi - fi;
      }
      return 0;
    }
    // 雅可比 J_ij = ∂r_i/∂p_j = -∂f/∂p_j
    int df(const Eigen::VectorXd& param, Eigen::MatrixXd& fjac) const {
      const double a = param[0], b = param[1], c = param[2];
      for (int i = 0; i < m_values; ++i) {
        const double xi = (*xx)[i];
        const double ex = std::exp(-c * xi);
        const double denom = 1.0 + b * ex;  // D
        const double D2 = denom * denom;    // D^2
        // f = a / D
        const double dfa = 1.0 / denom;
        const double dfb = -(a * ex) / D2;
        const double dfc = -(a * b * (-xi) * ex) / D2;  // 注意 ex' = -x*ex
        // r = y - f  → ∂r/∂p = -∂f/∂p
        fjac(i, 0) = -dfa;
        fjac(i, 1) = -dfb;
        fjac(i, 2) = -dfc;
      }
      return 0;
    }
  };

  Functor functor(3, n, &m_x, &m_y);
  Eigen::LevenbergMarquardt<Functor, double> lm(functor);
  lm.parameters.ftol = 1e-12;
  lm.parameters.xtol = 1e-12;
  lm.parameters.gtol = 1e-12;
  lm.parameters.maxfev = 400;

  Eigen::VectorXd pv = p;
  const auto status = lm.minimize(pv);
  m_p = pv;

  // 基本有效性检查
  const bool ok =
      std::isfinite(m_p[0]) && std::isfinite(m_p[1]) && std::isfinite(m_p[2]);
  if (!ok) return false;

  // 约束：a>0, b>0, c>0 更常见（可按需要放开）
  if (m_p[0] <= 0) m_p[0] = std::abs(m_p[0]);
  if (m_p[1] <= 0) m_p[1] = std::abs(m_p[1]);
  if (m_p[2] <= 0) m_p[2] = std::abs(m_p[2]);
  return (status > 0);
}

double Logist3PModel::predict(double x) const {
  const double a = m_p[0], b = m_p[1], c = m_p[2];
  const double ex = std::exp(-c * x);
  return a / (1.0 + b * ex);
}

double Logist3PModel::inverse(double y) const {
  // 解析反算： x = (1/c) [ ln b − ln(a/y − 1) ]
  const double a = m_p[0], b = m_p[1], c = m_p[2];
  // 解析可行范围（避免 log 负数/零）
  if (a > 0 && b > 0 && c != 0 && y > 0 && y < a) {
    const double t = a / y - 1.0;
    if (t > 0) {
      return (std::log(b) - std::log(t)) / c;
    }
  }
  // 回退：二分法（单调性：当 b>0,c>0 时递增）
  double lo = m_lowLin, hi = m_highLin;
  for (int i = 0; i < 80; ++i) {
    double mid = 0.5 * (lo + hi);
    double fm = predict(mid);
    if ((fm < y) ^ (predict(lo) < y))
      hi = mid;
    else
      lo = mid;
  }
  return 0.5 * (lo + hi);
}

std::string Logist3PModel::toString() const {
  std::ostringstream ss;
  ss << std::fixed << std::setprecision(6) << "a=" << m_p[0] << "\nb=" << m_p[1]
     << "\nc=" << m_p[2];
  return ss.str();
}

}  // namespace calib
