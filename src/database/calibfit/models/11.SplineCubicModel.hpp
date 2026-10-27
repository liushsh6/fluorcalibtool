#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp"
#include "PiecewiseFitMath.hpp"

namespace calibfit {

// Natural cubic spline on configurable knots, fitted by least squares over
// every calibrator. Adjacent spans are C2 continuous (not a polyline).
class SplineCubicModel final
    : public ModelCRTP<SplineCubicModel,FittingAlgo::SplineCubic,SplineAdapter> {
public:
  size_t min_points() const override {return 4;}
  size_t max_points() const override {return Limits::max_points;}

  // Empty breakpoints select automatic knots; one or more select manual spans.
  // GUI defaults to manual with one interior knot (two spans).
  bool configure_breakpoints(const double *cuts,size_t count) override {
    if (count >= Limits::max_spline_segments || (count && !cuts)) return false;
    for (size_t i=0;i<count;++i)
      if (!std::isfinite(cuts[i]) || (i && cuts[i]<=cuts[i-1])) return false;
    m_automatic=(count==0);
    m_count=count;
    for (size_t i=0;i<count;++i) m_cuts[i]=cuts[i];
    return true;
  }

  bool do_fit(const double *x,const double *y,size_t n) {
    if (n < 4 || n > Limits::max_points) return false;
    std::array<double,Limits::max_points> automaticCuts{};
    size_t count=m_count;
    const double *cuts=m_cuts.data();
    if (m_automatic) {
      std::array<double,Limits::max_points> concentrations{};
      for (size_t i=0;i<n;++i) {
        if (!std::isfinite(x[i])) return false;
        concentrations[i]=x[i];
      }
      std::sort(concentrations.begin(),concentrations.begin()+n);
      count=n-2;
      for (size_t i=1;i+1<n;++i) automaticCuts[i-1]=concentrations[i];
      cuts=automaticCuts.data();
    }
    segmented::Data data{};
    if (!segmented::prepare(x,y,n,cuts,count,data) ||
        n < data.segments+1) return false;
    constexpr size_t N=segmented::MaxPoint;
    std::array<std::array<double,N>,N> mat{};
    const size_t dim=data.segments+1;
    for(size_t i=0;i<n;++i)
      for(size_t j=0;j<dim;++j)
        mat[i][j]=segmented::natural_basis(data,j,data.x[i]);
    std::array<double,N> coeff{};
    if(!segmented::least_squares(mat,data.y,n,dim,coeff))return false;
    auto &p=params();
    CF_PB_SET(p,automatic_knots,m_automatic);
    CF_PB_CLEAR_REPEATED(p,segs);
    CF_PB_RESERVE_REPEATED(p,segs,data.segments);
    double direction=0.0;
    for(size_t i=0;i<data.segments;++i) {
      const double t=data.knots[i];
      double c=0.0,b=0.0,a=0.0,d=0.0;
      const double inside=t+(data.knots[i+1]-t)*1e-8;
      for(size_t j=0;j<dim;++j) {
        c+=coeff[j]*segmented::natural_basis(data,j,t,0);
        b+=coeff[j]*segmented::natural_basis(data,j,t,1);
        a+=coeff[j]*segmented::natural_basis(data,j,t,2)*.5;
        d+=coeff[j]*segmented::natural_basis(data,j,inside,3)/6.0;
      }
      b/=data.span;
      a/=data.span*data.span;
      d/=data.span*data.span*data.span;
      const double width=(data.knots[i+1]-t)*data.span;
      if(!segmented::monotone_polynomial(b,a,d,width,direction))return false;
      const float x0=static_cast<float>(data.left+t*data.span),
                  fc=static_cast<float>(c),fb=static_cast<float>(b),
                  fa=static_cast<float>(a),fd=static_cast<float>(d);
      if(!std::isfinite(x0)||!std::isfinite(fc)||!std::isfinite(fb)||
         !std::isfinite(fa)||!std::isfinite(fd))return false;
      auto *seg=CF_PB_ADD_MESSAGE(p,segs);
      if(!seg)return false;
      CF_PB_SET(*seg,x0,x0);
      CF_PB_SET(*seg,c,fc);
      CF_PB_SET(*seg,b,fb);
      CF_PB_SET(*seg,a,fa);
      CF_PB_SET(*seg,d,fd);
    }
    return true;
  }

  double eval_forward(double x) const {
    const auto &p=params();
    const int n=CF_PB_REPEATED_SIZE(p,segs);
    if(n<=0||!std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();
    int i=0;
    while(i+1<n&&x>=CF_PB_GET(CF_PB_REPEATED_AT(p,segs,i+1),x0))++i;
    const auto &s=CF_PB_REPEATED_AT(p,segs,i);
    const double dx=x-double(CF_PB_GET(s,x0));
    return double(CF_PB_GET(s,c))+
           dx*(double(CF_PB_GET(s,b))+
           dx*(double(CF_PB_GET(s,a))+dx*double(CF_PB_GET(s,d))));
  }

  double eval_inverse(double y) const {
    return segmented::invert([this](double x){return eval_forward(x);},
                             y,domain_low(),domain_high());
  }

  bool format_params(char *out,size_t cap) const {
    char *ptr=out;size_t left=cap;const auto &p=params();
    const int n=CF_PB_REPEATED_SIZE(p,segs);
    if(!detail::append_format(ptr,left,"Natural cubic spline: %d spans",n))
      return false;
    for(int i=0;i<n;++i) {
      const auto &s=CF_PB_REPEATED_AT(p,segs,i);
      if(!detail::append_format(ptr,left,
          "\nseg%d at %g: c=%g b=%g a=%g d=%g",i+1,
          double(CF_PB_GET(s,x0)),double(CF_PB_GET(s,c)),
          double(CF_PB_GET(s,b)),double(CF_PB_GET(s,a)),
          double(CF_PB_GET(s,d))))return false;
    }
    return true;
  }

private:
  std::array<double,Limits::max_spline_segments-1> m_cuts{};
  size_t m_count=0;
  bool m_automatic=true;
};

} // namespace calibfit
