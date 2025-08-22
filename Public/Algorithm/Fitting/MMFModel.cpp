#include "MMFModel.h"

#include <algorithm>
#include <limits>

namespace calib {

Eigen::VectorXd MMFModel::guessParams(const std::vector<double>& xs,
                                      const std::vector<double>& ys) {
  // 简单而稳健的启发式：
  // a ≈ 最小 x 附近的 y；c ≈ 最大 x 附近的 y
  // d 初始取 1；b ≈ x_mid^d，其中 x_mid 对应 y 接近 (a+c)/2 处
  const int n = (int)xs.size();
  int imin = 0, imax = 0;
  for (int i = 1; i < n; ++i) {
    if (xs[i] < xs[imin]) imin = i;
    if (xs[i] > xs[imax]) imax = i;
  }
  double a0 = ys[imin];
  double c0 = ys[imax];

  if (n >= 3) {
    // 更鲁棒：用三分位
    std::vector<double> ys_sorted = ys;
    std::sort(ys_sorted.begin(), ys_sorted.end());
    a0 = ys_sorted[std::max(0, n / 10)];
    c0 = ys_sorted[std::min(n - 1, (int)(0.9 * n))];
  }

  double d0 = 1.0;
  // 找 y ~ (a+c)/2 的点
  const double ym = 0.5 * (a0 + c0);
  double best_dx = std::numeric_limits<double>::infinity();
  double x_mid = xs[0];
  for (int i = 0; i < n; ++i) {
    double dx = std::abs(ys[i] - ym);
    if (dx < best_dx) {
      best_dx = dx;
      x_mid = xs[i];
    }
  }
  if (x_mid <= 0)
    x_mid = std::max(1e-6, *std::min_element(xs.begin(), xs.end()));

  double b0 = std::max(1e-9, std::pow(x_mid, d0));  // b = x_mid^d
  // 转回优化变量 p=[a,c,beta,delta]
  Eigen::VectorXd p0(4);
  p0 << a0, c0, std::log(b0), std::log(std::max(0.5, d0));
  return p0;
}

bool MMFModel::fit(const std::vector<double>& x, const std::vector<double>& y) {
  if (x.size() != y.size() || x.size() < 4) return false;
  for (double xi : x) {
    if (!(xi >= 0.0)) return false;  // 需要非负 x
  }

  // 初值
  Eigen::VectorXd p = guessParams(x, y);

  // 残差 functor + 数值雅可比
  Functor fun(x, y);
  Eigen::NumericalDiff<Functor> numDiff(fun);
  Eigen::LevenbergMarquardt<Eigen::NumericalDiff<Functor>, double> lm(numDiff);

  lm.parameters.maxfev = 400;
  lm.parameters.xtol = 1e-12;
  lm.parameters.ftol = 1e-12;
  lm.parameters.gtol = 1e-12;

  Eigen::LevenbergMarquardtSpace::Status status = lm.minimize(p);
  (void)status;  // 可打印调试

  // 保存真实参数
  theta_ = unpack(p);
  fitted_ = std::isfinite(theta_.a) && std::isfinite(theta_.b) &&
            std::isfinite(theta_.c) && std::isfinite(theta_.d) &&
            theta_.b > 0.0 && theta_.d > 0.0;
  return fitted_;
}

double MMFModel::predict(double x) const {
  if (!fitted_) return std::numeric_limits<double>::quiet_NaN();
  if (x < 0) x = 0;
  return model_y(x, theta_);
}

double MMFModel::inverse(double y) const {
  // 从公式反解：
  // y(b + x^d) = ab + c x^d
  // (y-c) x^d = (a-y) b
  // x = [ b * (a - y) / (y - c) ]^(1/d)
  if (!fitted_) return std::numeric_limits<double>::quiet_NaN();

  const double num = theta_.b * (theta_.a - y);
  const double den = (y - theta_.c);

  // 边界/非法
  if (std::abs(den) < 1e-15) {
    // y == c，趋于 +∞；返回上界
    return m_highLin;
  }
  double ratio = num / den;

  if (ratio <= 0.0 || !std::isfinite(ratio)) {
    // 求不出实数解，返回下界（或 NaN）
    return m_lowLin;
  }

  double x = std::pow(ratio, 1.0 / theta_.d);
  if (x < m_lowLin) x = m_lowLin;
  if (x > m_highLin) x = m_highLin;
  return x;
}

QString MMFModel::params() const {
  QStringList list;
  list.reserve(4);
  list << QString::number(theta_.a, 'g', 6) << QString::number(theta_.b, 'g', 6)
       << QString::number(theta_.c, 'g', 6)
       << QString::number(theta_.d, 'g', 6);
  return list.join(QLatin1Char(','));
}

QByteArray MMFModel::serialise() const {
  QByteArray out;
  QDataStream ds(&out, QIODevice::WriteOnly);
  ds.setVersion(QDataStream::Qt_4_8);
  // 独立的模型标签，避免与其它模型混淆（随便选一个未占用的）
  ds << quint8(0x10) << theta_.a << theta_.b << theta_.c << theta_.d;
  return out;
}

bool MMFModel::deserialise(QByteArray& in) {
  QDataStream ds(&in, QIODevice::ReadOnly);
  ds.setVersion(QDataStream::Qt_4_8);

  quint8 tag = 0;
  ds >> tag;
  if (tag != 0x10) return false;

  ds >> theta_.a >> theta_.b >> theta_.c >> theta_.d;
  if (ds.status() != QDataStream::Ok) return false;

  fitted_ = std::isfinite(theta_.a) && std::isfinite(theta_.b) &&
            std::isfinite(theta_.c) && std::isfinite(theta_.d) &&
            theta_.b > 0.0 && theta_.d > 0.0;
  return true;
}

}  // namespace calib
