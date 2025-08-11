#ifndef POLY5PMODEL_H
#define POLY5PMODEL_H

#include "Interface/FitModel.h"

namespace calib {

/**
 * @brief Five‑parameter polynomial calibration model (Poly5P)
 *
 * Equation (consistent with Scale.cpp):
 * \f[
 *   \ln C = a + b\,t + c\,t^{2} + d\,t^{3},\;\; t = \frac{R-R_{0}}{100}
 * \f]
 * where \f$C\f$ is concentration and \f$R\f$ is amplitude.
 * The five parameters stored in m_a are ordered as in Scale.cpp:
 * <pre>[ a3, a2, a1, a0, R0 ]</pre>
 * mapping to the original implementation:
 *   - m_a[0] – cubic term (a₃)
 *   - m_a[1] – quadratic term (a₂)
 *   - m_a[2] – linear term (a₁)
 *   - m_a[3] – constant term (a₀)
 *   - m_a[4] – reference amplitude R₀
 */

// 5. 多项式5点法  y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3
class Poly5PModel final : public FitModel {
 public:
  Poly5PModel() = default;
  ~Poly5PModel() override = default;

  /**
   * @brief Estimate parameters from paired points <x[i]=C, y[i]=R>.
   * @return true on success, false otherwise.
   */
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
    m_a[0] = tmp[3];  // cubic
    m_a[1] = tmp[2];  // quadratic
    m_a[2] = tmp[1];  // linear
    m_a[3] = tmp[0];  // constant
    m_a[4] = tmp[4];  // R0

    m_yMax = *std::max_element(nums.begin(), nums.end());
    return true;
  }

  /**
   * @brief Predict amplitude R from concentration C.
   */
  double predict(double concentration) const override {
    double amp = 0.0;
    // The helper expects max‑amplitude to limit the bisection search.
    calNums_poly5p(const_cast<double *>(m_a.data()), concentration, &amp,
                   m_yMax);
    return amp;
  }

  /**
   * @brief Invert: concentration from amplitude.
   */
  double inverse(double amplitude) const override {
    return poly5p(const_cast<double *>(m_a.data()), 5, amplitude);
  }

  std::string toString() const override {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "a0=" << m_a[3]    // constant term
        << "\na1=" << m_a[2]  // linear term
        << "\na2=" << m_a[1]  // quadratic term
        << "\na3=" << m_a[0]  // cubic term
        << "\nR0=" << std::setprecision(2) << m_a[4];
    return oss.str();
  }

  QByteArray serialise() const override {
    QByteArray ba;
    QDataStream ds(&ba, QIODevice::WriteOnly);
    ds.setByteOrder(QDataStream::LittleEndian);
    for (double p : m_a) ds << p;
    ds << m_yMax;
    return ba;
  }

  bool deserialise(QByteArray &in) override {
    if (in.size() < static_cast<int>((m_a.size() + 1) * sizeof(double)))
      return false;
    QDataStream ds(&in, QIODevice::ReadOnly);
    ds.setByteOrder(QDataStream::LittleEndian);
    for (double &p : m_a) ds >> p;
    ds >> m_yMax;
    return true;
  }

 private:
  std::array<double, 5> m_a{0, 0, 0, 0, 0};
  double m_yMax{0};
};

}  // namespace calib

#endif  // POLY5PMODEL_H
