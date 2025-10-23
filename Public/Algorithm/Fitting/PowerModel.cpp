#include "PowerModel.h"

#include "Database/Algo/Alg/Scale.h"  // 复用已有 linefit(y=kx+b)

namespace calib {

bool PowerModel::fit(const std::vector<double>& x,
                     const std::vector<double>& y) {
  if (x.size() != y.size() || x.size() < 2) return false;

  // 只使用 x>0 且 y>0 的点
  std::vector<double> lx;
  lx.reserve(x.size());
  std::vector<double> ly;
  ly.reserve(y.size());
  for (size_t i = 0; i < x.size(); ++i) {
    if (x[i] > 0.0 && y[i] > 0.0) {
      lx.push_back(std::log(x[i]));
      ly.push_back(std::log(y[i]));
    }
  }
  if (lx.size() < 2) return false;

  // 线性拟合 ln(y) = k * ln(x) + b0
  double ab[2] = {0.0, 0.0};  // ab[0]=k, ab[1]=b0
  if (!linefit(ab, lx.data(), ly.data(), static_cast<int>(lx.size()))) {
    return false;
  }

  // 恢复幂函数参数
  m_para[1] = ab[0];            // b = k
  m_para[0] = std::exp(ab[1]);  // a = exp(b0)

  return std::isfinite(m_para[0]) && std::isfinite(m_para[1]) &&
         m_para[0] > 0.0;
}

double PowerModel::predict(double x) const {
  // x<=0 时，幂函数在 b<=0 会无意义；做最基本保护。
  if (x <= 0.0) {
    if (m_para[1] > 0.0) return 0.0;
    return std::numeric_limits<double>::quiet_NaN();
  }
  return m_para[0] * std::pow(x, m_para[1]);
}

double PowerModel::inverse(double y) const {
  // y = a x^b  ->  x = (y/a)^(1/b)
  if (y <= 0.0 || m_para[0] <= 0.0 || std::abs(m_para[1]) < 1e-15)
    return std::numeric_limits<double>::quiet_NaN();

  const double ratio = y / m_para[0];
  if (ratio <= 0.0 || !std::isfinite(ratio))
    return std::numeric_limits<double>::quiet_NaN();

  double x = std::pow(ratio, 1.0 / m_para[1]);
  if (!std::isfinite(x)) return std::numeric_limits<double>::quiet_NaN();

  // 约束到线性搜索范围
  if (x < m_lowLin) x = m_lowLin;
  if (x > m_highLin) x = m_highLin;
  return x;
}

QByteArray PowerModel::serialise() const {
  QByteArray out;
  QDataStream ds(&out, QIODevice::WriteOnly);
  ds.setVersion(QDataStream::Qt_4_8);
  // 类内自定义标记，便于将来演进
  ds << quint8(0x0c) << m_para[0] << m_para[1];  // a, b
  return out;
}

bool PowerModel::deserialise(QByteArray& in) {
  QDataStream ds(&in, QIODevice::ReadOnly);
  ds.setVersion(QDataStream::Qt_4_8);

  quint8 tag = 0;
  ds >> tag;
  if (tag != 0x0c) return false;

  ds >> m_para[0] >> m_para[1];  // a, b
  if (ds.status() != QDataStream::Ok) return false;

  return std::isfinite(m_para[0]) && std::isfinite(m_para[1]) &&
         m_para[0] > 0.0;
}

std::string PowerModel::toString() const {
  std::ostringstream os;
  os << "a=" << m_para[0] << "\n"
     << "b=" << m_para[1];
  return os.str();
}

QString PowerModel::params() const {
  QStringList list;
  list.reserve(int(m_para.size()));
  for (const auto& v : m_para) list.append(QString::number(v, 'g', 6));
  return list.join(QLatin1Char(','));
}

}  // namespace calib
