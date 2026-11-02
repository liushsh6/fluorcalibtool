#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../core/ModelParameters.hpp"
#include "PiecewiseFitMath.hpp"

#include <array>
#include <cmath>
#if defined(CALIBFIT_DIAG_POLY)
#include <cstdio>
#endif

namespace calibfit {

// Configurable 2..5 degree polynomial regression.
// No knots: one global polynomial; with knots: C^(degree-1) joins.
// A strictly monotone fit is required to permit unambiguous inversion.
class PolyModel final : public ModelCRTP<PolyModel,FittingAlgo::Poly,core::ParamsPoly> {
public:
  size_t min_points() const override { return size_t(m_degree + 1); }
  size_t max_points() const override { return Limits::max_points; }

  bool restore_fit_configuration(const core::ParamsPoly& p) {
    if (p.segs_count<1 || p.segs_count>Limits::max_multiline_segments ||
        p.degree<2 || p.degree>5) return false;
    const size_t count=p.segs_count-1;
    for (size_t i=0;i<count;++i)
      if (!std::isfinite(p.segs[i+1].x0) ||
          !(p.segs[i+1].x0>p.segs[i].x0)) return false;
    m_degree=p.degree;
    m_count=count;
    for (size_t i=0;i<count;++i) m_cuts[i]=p.segs[i+1].x0;
    return true;
  }

  bool configure_polynomial_degree(unsigned degree) override {
    if (degree < 2 || degree > 5) return false;
    m_degree = degree;
    return true;
  }

  bool configure_breakpoints(const double *cuts, size_t count) override {
    if (count >= Limits::max_multiline_segments || (count && !cuts)) return false;
    for (size_t i=0;i<count;++i)
      if (!std::isfinite(cuts[i]) || (i && !(cuts[i]>cuts[i-1]))) return false;
    m_count=count;
    for (size_t i=0;i<count;++i) m_cuts[i]=cuts[i];
    return true;
  }

  bool do_fit(const double *x,const double *y,size_t n) {
    segmented::Data data{};
    if (!segmented::prepare(x,y,n,m_cuts.data(),m_count,data) ||
        n < m_degree + 1 + m_count) {
#if defined(CALIBFIT_DIAG_POLY)
      std::fprintf(stderr,"Poly diagnostic: prepare rejected n=%zu degree=%u cuts=%zu\\n",n,m_degree,m_count);
#endif
      return false;
    }
    constexpr size_t N=segmented::MaxPoint;
    const size_t dim=m_degree+1+m_count;
    std::array<std::array<double,N>,N> mat{};
    for (size_t i=0;i<n;++i) {
      const double t=data.x[i];
      double power=1;
      for (size_t j=0;j<=m_degree;++j) {
        mat[i][j]=power;
        power*=t;
      }
      for (size_t j=0;j<m_count;++j) {
        const double h=std::max(0.0,t-data.knots[j+1]);
        mat[i][m_degree+1+j]=std::pow(h,int(m_degree));
      }
    }
    std::array<double,N> coeff{};
    if (!segmented::least_squares_inplace(mat,data.y,n,dim,coeff)) {
#if defined(CALIBFIT_DIAG_POLY)
      std::fprintf(stderr,"Poly diagnostic: QR rejected n=%zu dim=%zu\\n",n,dim);
#endif
      return false;
    }

    auto &p=params();
    CF_PB_SET(p,degree,m_degree);
    CF_PB_CLEAR_REPEATED(p,segs);
    CF_PB_RESERVE_REPEATED(p,segs,data.segments);
    double direction=0.0;
    for (size_t i=0;i<data.segments;++i) {
      const double t=data.knots[i];
      const double width=data.knots[i+1]-t;
      std::array<double,6> local{};
      for (size_t j=0;j<=m_degree;++j) {
        for (size_t k=j;k<=m_degree;++k)
          local[j]+=coeff[k]*segmented::binomial(k,j)*std::pow(t,int(k-j));
        for (size_t k=0;k<m_count;++k) {
          if (i<=k) continue;
          const double h=t-data.knots[k+1];
          local[j]+=coeff[m_degree+1+k]*segmented::binomial(m_degree,j)*
                    std::pow(h,int(m_degree-j));
        }
      }
      if (!segmented::monotone_power_polynomial(local,m_degree,width,direction)) {
#if defined(CALIBFIT_DIAG_POLY)
        std::fprintf(stderr,"Poly diagnostic: monotonicity rejected n=%zu seg=%zu width=%g local=%g,%g,%g,%g,%g,%g\\n",n,i,width,local[0],local[1],local[2],local[3],local[4],local[5]);
#endif
        return false;
      }
      auto *seg=CF_PB_ADD_MESSAGE(p,segs);
      if (!seg) return false;
      const float x0=static_cast<float>(data.left+t*data.span);
      if (!std::isfinite(x0)) {
#if defined(CALIBFIT_DIAG_POLY)
        std::fprintf(stderr,"Poly diagnostic: x0 not finite n=%zu seg=%zu\\n",n,i);
#endif
        return false;
      }
      CF_PB_SET(*seg,x0,x0);
      for (size_t j=0;j<=m_degree;++j) {
        const float value=static_cast<float>(local[j]/std::pow(data.span,int(j)));
        if (!std::isfinite(value)) {
#if defined(CALIBFIT_DIAG_POLY)
          std::fprintf(stderr,"Poly diagnostic: coeff not finite n=%zu seg=%zu power=%zu\\n",n,i,j);
#endif
          return false;
        }
        CF_PB_ADD_SCALAR(*seg,coeffs,value);
      }
    }
    return true;
  }

  double eval_forward(double x) const {
    const auto &p=params();
    const int n=CF_PB_REPEATED_SIZE(p,segs);
    const unsigned degree=unsigned(CF_PB_GET(p,degree));
    if (!std::isfinite(x) || n<=0 || degree<2 || degree>5)
      return std::numeric_limits<double>::quiet_NaN();
    int i=0;
    while (i+1<n && x>=CF_PB_GET(CF_PB_REPEATED_AT(p,segs,i+1),x0)) ++i;
    const auto &s=CF_PB_REPEATED_AT(p,segs,i);
    if (CF_PB_REPEATED_SIZE(s,coeffs)!=int(degree+1))
      return std::numeric_limits<double>::quiet_NaN();
    const double dx=x-double(CF_PB_GET(s,x0));
    double result=0;
    for (int j=int(degree);j>=0;--j)
      result=result*dx+double(CF_PB_REPEATED_AT(s,coeffs,j));
    return result;
  }

  double eval_inverse(double y) const {
    return segmented::invert([this](double x){return eval_forward(x);},
                             y,domain_low(),domain_high());
  }

  bool format_params(char *out,size_t cap) const {
    char *ptr=out;size_t left=cap;
    const auto &p=params();
    const int n=CF_PB_REPEATED_SIZE(p,segs);
    const int degree=int(CF_PB_GET(p,degree));
    if (!detail::append_format(ptr,left,"Polynomial degree %d: %d segments",degree,n))
      return false;
    for (int i=0;i<n;++i) {
      const auto &s=CF_PB_REPEATED_AT(p,segs,i);
      if (!detail::append_format(ptr,left,"\nseg%d at %g: ",i+1,
                                 double(CF_PB_GET(s,x0)))) return false;
      for (int j=0;j<CF_PB_REPEATED_SIZE(s,coeffs);++j)
        if (!detail::append_format(ptr,left,"%s%g*dx^%d",
              j ? " + " : "",double(CF_PB_REPEATED_AT(s,coeffs,j)),j))
          return false;
    }
    return true;
  }

private:
  std::array<double,Limits::max_multiline_segments-1> m_cuts{};
  size_t m_count=0;
  unsigned m_degree=2;
};
} // namespace calibfit
