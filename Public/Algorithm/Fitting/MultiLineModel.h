#ifndef MULTILINEMODEL_H
#define MULTILINEMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 7. 分段线性  y = k_i x + b_i   (x_i ≤ x < x_{i+1})
class MultiLineModel : public FitModel {
  std::vector<double> m_k;       // 段斜率
  std::vector<double> m_b;       // 段截距
  std::vector<double> m_breaks;  // 断点 (size = k.size()+1)
 public:
  bool fit(const std::vector<double>& x,
           const std::vector<double>& y) override {
    // 训练：x、y 必须等长且 ≥3，重复 x 自动剔除（取首值）
    if (x.size() != y.size() || x.size() < 3) {
      // throw std::invalid_argument(
      //     "MultiLineModel::fit — need ≥3 paired samples");
      return false;
    }

    // 1. 升序排序 & 去重（保留首个出现点）
    std::vector<std::pair<double, double>> pts(x.size());
    for (size_t i = 0; i < x.size(); ++i) pts[i] = {x[i], y[i]};
    std::sort(pts.begin(), pts.end(),
              [](auto& a, auto& b) { return a.first < b.first; });
    pts.erase(std::unique(pts.begin(), pts.end(),
                          [](auto& a, auto& b) {
                            return std::abs(a.first - b.first) <
                                   1e-12;  // same x
                          }),
              pts.end());
    if (pts.size() < 3) {
      // throw std::invalid_argument(
      //     "MultiLineModel::fit — duplicated x leads to <3 points");
      return false;
    }

    // 2. 计算段参数
    const size_t segCnt = pts.size() - 1;
    m_k.resize(segCnt);
    m_b.resize(segCnt);
    m_breaks.resize(pts.size());

    for (size_t i = 0; i < segCnt; ++i) {
      const double dx = pts[i + 1].first - pts[i].first;
      if (std::abs(dx) < 1e-12) {
        // throw std::runtime_error("zero length segment");
        return false;
      }

      const double dy = pts[i + 1].second - pts[i].second;
      m_k[i] = dy / dx;
      if (std::abs(m_k[i]) < 1e-12) {
        // throw std::runtime_error("zero slope segment");
        return false;
      }

      m_b[i] = pts[i].second - m_k[i] * pts[i].first;
      m_breaks[i] = pts[i].first;
    }
    m_breaks.back() = pts.back().first;

    m_lowLin = m_breaks.front();
    m_highLin = m_breaks.back();
    return true;
  }

  double predict(double x) const override {
    if (m_k.empty()) {
      // throw std::logic_error("predict — model not trained");
      return 0;
    }

    // upper_bound 找到第一个 >x 的断点，然后 -1 得到区间索引
    auto it = std::upper_bound(std::next(m_breaks.begin()), m_breaks.end(), x);
    size_t seg = std::distance(m_breaks.begin(), it);
    if (seg == 0) {
      seg = 0;
    } else {
      seg -= 1;
    }
    if (seg >= m_k.size()) seg = m_k.size() - 1;  // 高于最大断点
    return m_k[seg] * x + m_b[seg];
  }

  double inverse(double y) const override {
    if (m_k.empty()) {
      // throw std::logic_error("inverse — model not trained");
      return 0;
    }

    // 1. 定位段（通过 y 区间）
    const bool inc = m_k.front() > 0;  // 单调方向
    size_t seg = m_k.size();
    for (size_t i = 0; i < m_k.size(); ++i) {
      const double y0 = m_k[i] * m_breaks[i] + m_b[i];
      const double y1 = m_k[i] * m_breaks[i + 1] + m_b[i];
      if ((inc && y >= y0 && y <= y1) || (!inc && y <= y0 && y >= y1)) {
        seg = i;
        break;
      }
    }

    // 2. 超范围外推
    if (seg == m_k.size())
      seg = inc ? (y < m_k.front() * m_breaks.front() + m_b.front()
                       ? 0
                       : m_k.size() - 1)
                : (y > m_k.front() * m_breaks.front() + m_b.front()
                       ? 0
                       : m_k.size() - 1);
    return (y - m_b[seg]) / m_k[seg];
  }

  std::string toString() const override {
    std::ostringstream ss;
    for (size_t i = 0; i < m_k.size(); ++i) {
      ss << "seg" << i << ": k=" << m_k[i] << " ,b=" << m_b[i];
      if (i + 1 < m_k.size()) ss << "\n";
    }
    return ss.str();
  }

  QByteArray serialise() const override {
    QByteArray buf;
    QDataStream ds(&buf, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    ds << quint8(0x07);

    const quint32 n = static_cast<quint32>(m_k.size());
    ds << n;
    for (size_t i = 0; i < n; ++i) {
      ds << m_k[i] << m_b[i] << m_breaks[i];
    }
    ds << m_breaks.back();
    ds << m_lowLin << m_highLin;
    return buf;
  }

  bool deserialise(QByteArray& in) override {
    m_k.clear();
    m_b.clear();
    m_breaks.clear();

    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x07) return false;

    quint32 n = 0;
    ds >> n;
    if (ds.status() != QDataStream::Ok) return false;

    m_k.resize(n);
    m_b.resize(n);
    m_breaks.resize(n + 1);
    for (size_t i = 0; i < n; ++i) {
      ds >> m_k[i] >> m_b[i] >> m_breaks[i];
    }
    ds >> m_breaks[n] >> m_lowLin >> m_highLin;
    return ds.status() == QDataStream::Ok;
  }

  QString params() const override {
    auto toList = [](const auto& vec) {
      QStringList lst;
      lst.reserve(int(vec.size()));
      for (const auto& v : vec) lst.append(QString::number(v, 'g', 6));
      return lst;
    };

    const QString p = toList(m_k).join(QLatin1Char(','));
    const QString x = toList(m_b).join(QLatin1Char(','));
    const QString y = toList(m_breaks).join(QLatin1Char(','));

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

#endif  // MULTILINEMODEL_H
