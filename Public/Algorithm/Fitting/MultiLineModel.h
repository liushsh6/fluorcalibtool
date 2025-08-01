#ifndef MULTILINEMODEL_H
#define MULTILINEMODEL_H

#include "Interface/FitModel.h"

namespace calib {

// 7. 分段线性  y = k_i x + b_i   (x_i ≤ x < x_{i+1})

class MultiLineModel : public FitModel {
  std::vector<double> m_para;  // k,b,xmin,... (per‑segment 3 值)
  std::vector<int> m_cuts;     // segment start indices
  int m_segCnt = 0;

  /* --- 把 N 个点平均切成 segCnt 段，首索引恒为 0 --- */
  static std::vector<int> computeCuts(int nPts, int segCnt) {
    segCnt = std::max(1, std::min(segCnt, nPts - 1));
    std::vector<int> cuts(segCnt + 1, 0);
    int base = (nPts - 1) / segCnt;  // 每段最少跨 base+1 个点
    int rem = (nPts - 1) % segCnt;   // 余数前 rem 段各多 1
    for (int i = 1; i <= segCnt; ++i)
      cuts[i] = cuts[i - 1] + base + (i <= rem ? 1 : 0);
    return cuts;
  }

 public:
  explicit MultiLineModel(int segCnt = 0) : m_segCnt(segCnt) {}

  explicit MultiLineModel(std::vector<int> cuts = {})
      : m_cuts(std::move(cuts)) {}

  bool fit(const std::vector<double> &x,
           const std::vector<double> &y) override {
    if (x.size() != y.size() || x.size() < 2) return false;

    /* 1) 生成 m_cuts */
    if (m_segCnt <= 0) {  // “默认折线”：逐点分段
      m_cuts.resize(x.size());
      std::iota(m_cuts.begin(), m_cuts.end(), 0);
    } else {
      m_cuts = computeCuts(static_cast<int>(x.size()), m_segCnt);
    }

    int seg = static_cast<int>(m_cuts.size()) - 1;
    m_para.resize(seg * 3);

    /* 2) 每段做最小二乘 */
    for (int s = 0; s < seg; ++s) {
      int i0 = m_cuts[s];
      int i1 = m_cuts[s + 1];         // inclusive
      if (i1 - i0 < 1) return false;  // 至少两个点

      double sumx = 0, sumy = 0, sumxx = 0, sumxy = 0;
      int n = i1 - i0 + 1;
      for (int i = i0; i <= i1; ++i) {
        sumx += x[i];
        sumy += y[i];
        sumxx += x[i] * x[i];
        sumxy += x[i] * y[i];
      }
      double denom = n * sumxx - sumx * sumx;
      if (std::fabs(denom) < 1e-15) return false;
      double k = (n * sumxy - sumx * sumy) / denom;
      double b = (sumy - k * sumx) / n;
      m_para[3 * s] = k;
      m_para[3 * s + 1] = b;
      m_para[3 * s + 2] = x[i0];  // xmin
    }
    return true;
  }
  double predict(double x) const override {
    if (m_para.empty()) throw std::runtime_error("not fitted");
    int seg = static_cast<int>(m_para.size()) / 3;
    int idx = 0;
    for (int i = seg - 1; i >= 0; --i)
      if (x >= m_para[3 * i + 2]) {
        idx = i;
        break;
      }
    return m_para[3 * idx] * x + m_para[3 * idx + 1];
  }
  double inverse(double y) const override {
    int seg = static_cast<int>(m_para.size()) / 3;
    for (int i = 0; i < seg; ++i) {
      double k = m_para[3 * i], b = m_para[3 * i + 1];
      if (std::fabs(k) < 1e-15) continue;
      double x = (y - b) / k;
      if (x >= m_para[3 * i + 2] &&
          (i == seg - 1 || x <= m_para[3 * (i + 1) + 2]))
        return x;
    }
    throw std::runtime_error("y outside range");
  }
  // std::string serialise() const override {
  //   std::ostringstream os;
  //   os << "MLN;" << detail::joinDoubles(m_para) << ';'
  //      << detail::joinInts(m_cuts);
  //   return os.str();
  // }
  // bool deserialise(const std::string &s) override {
  //   if (s.find("MLN;") != 0) return false;
  //   auto semi = s.find(';', 4);
  //   if (semi == std::string::npos) return false;
  //   m_para = detail::splitDoubles(s.substr(4, semi - 4));
  //   m_cuts = detail::splitInts(s.substr(semi + 1));
  //   return (m_para.size() % 3 == 0) && (m_cuts.size() >= 2);
  // }

  QByteArray serialise() const override {
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_4_8);
    ds << quint8(0x07) << m_para << m_cuts;
    return out;
  }

  bool deserialise(QByteArray &in) override {
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setVersion(QDataStream::Qt_4_8);

    quint8 tag;
    ds >> tag;
    if (tag != 0x07) return false;
    ds >> m_para >> m_cuts;
    return ds.status() == QDataStream::Ok;
  }

  std::string toString() const override {
    std::ostringstream os;
    int seg = static_cast<int>(m_para.size()) / 3;
    for (int i = 0; i < seg; ++i) {
      // if (i) os << " | ";
      os << "seg" << i << ": k=" << m_para[3 * i] << ", b=" << m_para[3 * i + 1]
         << ", x_min=" << m_para[3 * i + 2] << "\n";
    }
    return os.str();
  }
};

}  // namespace calib

#endif  // MULTILINEMODEL_H
