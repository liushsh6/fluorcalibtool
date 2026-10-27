// Continuous segmented linear least-squares regression (hinge basis).
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp"
#include "PiecewiseFitMath.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace calibfit {

class MultiLineModel final
    : public ModelCRTP<MultiLineModel, FittingAlgo::MultiLine, MultiLineAdapter> {
public:
  size_t min_points() const override { return 3; }
  size_t max_points() const override { return Limits::max_points; }

  bool configure_breakpoints(const double *knots, size_t count) override {
    if (count >= Limits::max_multiline_segments || (count && !knots))
      return false;
    for (size_t i = 0; i < count; ++i) {
      if (!std::isfinite(knots[i]) || (i && knots[i] <= knots[i - 1]))
        return false;
    }
    m_knotCount = count;
    for (size_t i = 0; i < count; ++i)
      m_knots[i] = knots[i];
    return true;
  }

  bool do_fit(const double *x, const double *y, size_t n) {
    if (n < 3 || n > Limits::max_points || m_knotCount + 2 > n)
      return false;
    std::array<std::pair<double, double>, Limits::max_points> pts{};
    for (size_t i = 0; i < n; ++i) {
      if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
        return false;
      pts[i] = {x[i], y[i]};
    }
    std::sort(pts.begin(), pts.begin() + n);
    for (size_t i = 1; i < n; ++i)
      if (!(pts[i].first > pts[i - 1].first))
        return false;

    const double lo = pts[0].first, hi = pts[n - 1].first;
    const double span = hi - lo;
    if (!(span > 0.0) || !std::isfinite(span))
      return false;
    for (size_t i = 0; i < m_knotCount; ++i) {
      const double k = m_knots[i];
      if (!(lo < k && k < hi))
        return false;
      // Deliberately limit breakpoints to observed calibrator concentrations.
      bool found = false;
      for (size_t j = 1; j + 1 < n; ++j)
        if (std::abs(pts[j].first - k) <=
            1e-10 * std::max(1.0, std::abs(k)))
          found = true;
      if (!found)
        return false;
    }

    // Design: y = a + b*t + sum(c_j * max(0, t - t_j)).
    // Centering/scaling x improves conditioning for large concentration ranges.
    const size_t d = m_knotCount + 2;
    constexpr size_t Max = Limits::max_points;
    std::array<std::array<double, Max>, Max> design{};
    std::array<double, Max> observed{}, coeff{};
    for (size_t i = 0; i < n; ++i) {
      const double t = (pts[i].first - lo) / span;
      design[i][0] = 1.0;
      design[i][1] = t;
      for (size_t j = 0; j < m_knotCount; ++j)
        design[i][j+2] = std::max(0.0,(t-(m_knots[j]-lo)/span));
      observed[i] = pts[i].second;
    }
    // Column-pivoted, reorthogonalized QR avoids squaring the condition
    // number as the previous normal equations did.
    if (!segmented::least_squares(design,observed,n,d,coeff))
      return false;

    // Each piece is y=k_i*x+b_i. Enforce a unique inverse by requiring
    // every slope to have the same nonzero sign.
    std::array<double, Limits::max_multiline_segments> slopes{};
    double delta = coeff[1], direction = 0.0;
    for (size_t i = 0; i <= m_knotCount; ++i) {
      if (i)
        delta += coeff[i + 1];
      slopes[i] = delta / span;
      if (!std::isfinite(slopes[i]) ||
          std::abs(slopes[i]) <= 1e-14)
        return false;
      if (i == 0)
        direction = (slopes[i] > 0.0 ? 1.0 : -1.0);
      if (slopes[i] * direction <= 0.0)
        return false;
    }

    auto &p = params();
    CF_PB_CLEAR_REPEATED(p, segs);
    CF_PB_RESERVE_REPEATED(p, segs, m_knotCount + 1);
    double prevK = 0.0, prevB = 0.0;
    for (size_t i = 0; i <= m_knotCount; ++i) {
      const double x0 = (i == 0 ? lo : m_knots[i - 1]);
      const double k = static_cast<float>(slopes[i]);
      // Reuse the preceding piece's value to ensure continuity at joins.
      const double y0 = (i == 0 ? coeff[0] : prevK * x0 + prevB);
      const double b = static_cast<float>(y0 - k * x0);
      if (!std::isfinite(k) || !std::isfinite(b) || k * direction <= 0.0)
        return false;
      auto *seg = CF_PB_ADD_MESSAGE(p, segs);
      if (!seg)
        return false;
      CF_PB_SET(*seg, x0, static_cast<float>(x0));
      CF_PB_SET(*seg, k, static_cast<float>(k));
      CF_PB_SET(*seg, b, static_cast<float>(b));
      prevK = k;
      prevB = b;
    }
    return true;
  }

  double eval_forward(double x) const {
    const auto &p = params();
    const int n = CF_PB_REPEATED_SIZE(p, segs);
    if (n <= 0 || !std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();
    int idx = 0;
    for (int i = 1; i < n; ++i)
      if (x >= double(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, i), x0)))
        idx = i;
      else
        break;
    const auto &seg = CF_PB_REPEATED_AT(p, segs, idx);
    return double(CF_PB_GET(seg, k)) * x + double(CF_PB_GET(seg, b));
  }

  double eval_inverse(double y) const {
    const auto &p = params();
    const int n = CF_PB_REPEATED_SIZE(p, segs);
    if (n <= 0 || !std::isfinite(y))
      return std::numeric_limits<double>::quiet_NaN();
    const double firstSlope = double(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, 0), k));
    if (!std::isfinite(firstSlope) || firstSlope == 0.0)
      return std::numeric_limits<double>::quiet_NaN();
    const double direction = firstSlope > 0.0 ? 1.0 : -1.0;
    for (int i = 0; i < n; ++i) {
      const auto &seg = CF_PB_REPEATED_AT(p, segs, i);
      const double k = double(CF_PB_GET(seg, k)), b = double(CF_PB_GET(seg, b));
      if (!std::isfinite(k) || !std::isfinite(b) || k * direction <= 0.0)
        return std::numeric_limits<double>::quiet_NaN();
      const double x = (y - b) / k;
      const double left = double(CF_PB_GET(seg, x0));
      const double right = i + 1 < n
          ? double(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, i + 1), x0))
          : std::numeric_limits<double>::infinity();
      if (x >= left - 1e-6 * std::max(1.0, std::abs(left)) &&
          x <= right + (std::isfinite(right) ? 1e-6 * std::max(1.0, std::abs(right)) : 0))
        return x;
    }
    const auto &first = CF_PB_REPEATED_AT(p, segs, 0);
    const double start = double(CF_PB_GET(first, x0));
    const double yStart = start * firstSlope + double(CF_PB_GET(first, b));
    const int idx = ((y - yStart) * direction < 0.0) ? 0 : n - 1;
    const auto &seg = CF_PB_REPEATED_AT(p, segs, idx);
    return (y - double(CF_PB_GET(seg, b))) / double(CF_PB_GET(seg, k));
  }

  bool format_params(char *out, size_t cap) const {
    if (!out || !cap)
      return false;
    char *ptr = out;
    size_t remain = cap;
    const auto &p = params();
    const int n = CF_PB_REPEATED_SIZE(p, segs);
    if (!detail::append_format(ptr, remain, "Continuous segmented linear [%g, %g] (%d pieces)",
                               domain_low(), domain_high(), n))
      return false;
    for (int i = 0; i < n; ++i) {
      const auto &s = CF_PB_REPEATED_AT(p, segs, i);
      const double right = i + 1 < n
          ? double(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, i + 1), x0))
          : domain_high();
      if (!detail::append_format(ptr, remain,
            "\nseg%d[%g, %g]: k=%g, b=%g", i + 1,
            double(CF_PB_GET(s, x0)), right,
            double(CF_PB_GET(s, k)), double(CF_PB_GET(s, b))))
        return false;
    }
    return true;
  }

private:
  std::array<double, Limits::max_multiline_segments - 1> m_knots{};
  size_t m_knotCount = 0;
};

} // namespace calibfit
