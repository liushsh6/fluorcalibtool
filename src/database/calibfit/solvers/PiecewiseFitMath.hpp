#pragma once
#include "../iface/ICalibModel.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace calibfit {
namespace segmented {

constexpr size_t MaxPoint = Limits::max_points;
constexpr size_t MaxDimension = Limits::max_points;
constexpr size_t MaxSegment = Limits::max_spline_segments;

struct Data {
  std::array<double, MaxPoint> x{}, y{};
  double left = 0.0, span = 1.0;
  size_t n = 0, segments = 0;
  std::array<double, MaxSegment + 1> knots{}; // normalized [0,1]
};

// Reject duplicate concentrations and discontinuous/unsorted user breakpoints.
// Reuse each and every sample in the least-squares regression.
inline bool prepare(const double *x, const double *y, size_t n,
                    const double *cuts, size_t count, Data &d) {
  if (!x || !y || n < 3 || n > MaxPoint ||
      count >= MaxSegment || (count && !cuts)) return false;
  std::array<std::pair<double,double>, MaxPoint> sorted{};
  for (size_t i=0;i<n;++i) {
    if (!std::isfinite(x[i]) || !std::isfinite(y[i])) return false;
    sorted[i]={x[i],y[i]};
  }
  std::sort(sorted.begin(),sorted.begin()+n);
  d.left=sorted[0].first;
  d.span=sorted[n-1].first-d.left;
  if (!(d.span>0.0) || !std::isfinite(d.span)) return false;
  for (size_t i=0;i<n;++i) {
    if (i && !(sorted[i].first>sorted[i-1].first)) return false;
    d.x[i]=(sorted[i].first-d.left)/d.span;
    d.y[i]=sorted[i].second;
  }
  d.n=n; d.segments=count+1;
  d.knots[0]=0.0; d.knots[count+1]=1.0;
  for (size_t j=0;j<count;++j) {
    if (!std::isfinite(cuts[j]) ||
        !(cuts[j]>d.left && cuts[j]<d.left+d.span) ||
        (j && !(cuts[j]>cuts[j-1]))) return false;
    bool found=false;
    for(size_t i=1;i+1<n;++i)
      if (std::abs(sorted[i].first-cuts[j]) <= 1e-10 *
          std::max(1.0,std::abs(cuts[j]))) found=true;
    if (!found) return false;
    d.knots[j+1]=(cuts[j]-d.left)/d.span;
  }
  return true;
}

// Pivoted modified Gram-Schmidt QR, avoiding normal-equation conditioning.
inline bool least_squares_inplace(std::array<std::array<double,MaxDimension>,MaxPoint>& q,
                          const std::array<double,MaxPoint>& y, size_t n,
                          size_t dim, std::array<double,MaxDimension>& coeff) {
  if (!dim || dim>n || n>MaxPoint) return false;
  // The caller provides a disposable design matrix; pivoted QR operates
  // in place to avoid a second 16x16 double buffer on the MCU stack.
  std::array<std::array<double,MaxDimension>,MaxDimension> r{};
  std::array<double,MaxDimension> norms{}, rhs{};
  std::array<size_t,MaxDimension> permutation{};
  for (size_t j=0;j<dim;++j) {
    permutation[j]=j;
    for(size_t i=0;i<n;++i) norms[j]+=q[i][j]*q[i][j];
  }
  double scale=*std::max_element(norms.begin(),norms.begin()+dim);
  if (!(scale>0) || !std::isfinite(scale)) return false;
  for(size_t k=0;k<dim;++k) {
    size_t best=k;
    for(size_t j=k+1;j<dim;++j) if(norms[j]>norms[best])best=j;
    if(best!=k) {
      for(size_t i=0;i<n;++i) std::swap(q[i][k],q[i][best]);
      for(size_t i=0;i<k;++i)std::swap(r[i][k],r[i][best]);
      std::swap(norms[k],norms[best]);
      std::swap(permutation[k],permutation[best]);
    }
    double sq=0.0;
    for(size_t i=0;i<n;++i)sq+=q[i][k]*q[i][k];
    if (!(sq>scale*1e-13) || !std::isfinite(sq))return false;
    r[k][k]=std::sqrt(sq);
    for(size_t i=0;i<n;++i)q[i][k]/=r[k][k];
    for(size_t i=0;i<n;++i)rhs[k]+=q[i][k]*y[i];
    for(size_t j=k+1;j<dim;++j) {
      double dot=0.0;
      for(size_t i=0;i<n;++i)dot+=q[i][k]*q[i][j];
      for(size_t i=0;i<n;++i)q[i][j]-=dot*q[i][k];
      // One re-orthogonalization step helps when knots are close.
      double correction=0.0;
      for(size_t i=0;i<n;++i)correction+=q[i][k]*q[i][j];
      for(size_t i=0;i<n;++i)q[i][j]-=correction*q[i][k];
      r[k][j]=dot+correction;
      norms[j]=0.0;
      for(size_t i=0;i<n;++i)norms[j]+=q[i][j]*q[i][j];
    }
  }
  std::array<double,MaxDimension> temp{};
  for(size_t k=dim;k-- > 0;) {
    double v=rhs[k];
    for(size_t j=k+1;j<dim;++j)v-=r[k][j]*temp[j];
    temp[k]=v/r[k][k];
    if(!std::isfinite(temp[k]))return false;
  }
  coeff.fill(0.0);
  for(size_t j=0;j<dim;++j)coeff[permutation[j]]=temp[j];
  return true;
}

// Keep the non-destructive form for callers that must retain their input.
inline bool least_squares(
    const std::array<std::array<double,MaxDimension>,MaxPoint>& a,
    const std::array<double,MaxPoint>& y, size_t n,
    size_t dim, std::array<double,MaxDimension>& coeff) {
  auto copy=a;
  return least_squares_inplace(copy,y,n,dim,coeff);
}

// Normalized natural-cubic truncated power spline basis.
inline double positive_power(double x, unsigned degree) {
  if(x<=0.0)return 0.0;
  if(degree==1)return x;
  if(degree==2)return x*x;
  return x*x*x;
}
inline double natural_basis(const Data &d, size_t idx, double t, unsigned derivative=0) {
  if (idx==0) return derivative ? 0.0 : 1.0;
  if (idx==1) return derivative==0 ? t : (derivative==1 ? 1.0 : 0.0);
  // K nodes, K-2 basis functions: D_j - D_(K-2), j=0..K-3.
  const size_t K=d.segments+1;
  const size_t j=idx-2;
  auto D=[&](size_t k)->double {
    const double knot=d.knots[k], end=d.knots[K-1];
    const double den=end-knot;
    const double p=positive_power(t-knot,3-derivative);
    const double q=positive_power(t-end,3-derivative);
    const double scale= derivative==0 ? 1.0 : (derivative==1?3.0:(derivative==2?6.0:6.0));
    if(derivative==3)
      return 6.0*(t>knot?1.0:0.0)/den -
             6.0*(t>end?1.0:0.0)/den;
    return scale*(p-q)/den;
  };
  return D(j)-D(K-2);
}
// Binomial coefficient for the supported small polynomial degrees (<= 5).
inline double binomial(size_t n,size_t k) {
  double v=1;
  for (size_t i=1;i<=k;++i) v=v*double(n-i+1)/double(i);
  return v;
}

inline double power_value(const std::array<double,6>& a,int degree,double x) {
  double y=a[size_t(degree)];
  for (int i=degree-1;i>=0;--i) y=y*x+a[size_t(i)];
  return y;
}

// All real roots of a polynomial of degree <= 3 on [lo,hi]. Isolate
// intervals using derivative roots so even tangencies are checked.
inline size_t polynomial_roots(const std::array<double,6>& a,int degree,
                              double lo,double hi,std::array<double,6>& roots) {
  if (degree<=0) return 0;
  if (degree==1) {
    if (a[1]==0) return 0;
    const double r=-a[0]/a[1];
    if (r<lo || r>hi || !std::isfinite(r)) return 0;
    roots[0]=r;
    return 1;
  }
  std::array<double,6> derivative{};
  for (int j=1;j<=degree;++j) derivative[size_t(j-1)]=j*a[size_t(j)];
  std::array<double,6> turning{};
  const size_t num=polynomial_roots(derivative,degree-1,lo,hi,turning);
  std::array<double,8> boundaries{};
  boundaries[0]=lo;
  for (size_t j=0;j<num;++j) boundaries[j+1]=turning[j];
  boundaries[num+1]=hi;
  size_t found=0;
  for (size_t j=0;j<=num;++j) {
    double left=boundaries[j], right=boundaries[j+1];
    double yl=power_value(a,degree,left);
    const double yr=power_value(a,degree,right);
    double root=std::numeric_limits<double>::quiet_NaN();
    if (yl==0.0) root=left;
    else if (yl*yr<0) {
      for (int iter=0;iter<65;++iter) {
        const double mid=(left+right)*0.5;
        const double ym=power_value(a,degree,mid);
        if ((ym>0)==(yl>0)) {left=mid;yl=ym;} else right=mid;
      }
      root=(left+right)*0.5;
    } else if (yr==0.0) root=right;
    if (std::isfinite(root) &&
        (found==0 || std::abs(root-roots[found-1])>1e-12*(1+std::abs(root))))
      roots[found++]=root;
  }
  return found;
}

// Check exact derivative extrema, not sparse samples that can miss
// nonmonotone intervals. A zero derivative is rejected conservatively.
inline bool monotone_power_polynomial(const std::array<double,6>& coeff,
                                      unsigned degree,double width,double &direction) {
  if (!(width>0) || degree<1 || degree>5) return false;
  std::array<double,6> slope{};
  for (unsigned j=1;j<=degree;++j) slope[j-1]=double(j)*coeff[j];
  std::array<double,6> curvature{};
  for (unsigned j=1;j<degree;++j) curvature[j-1]=double(j)*slope[j];
  std::array<double,6> extrema{};
  const size_t n=degree>2 ? polynomial_roots(curvature,int(degree)-2,0.0,width,extrema) : 0;
  double lower=std::min(power_value(slope,int(degree)-1,0),
                        power_value(slope,int(degree)-1,width));
  double upper=std::max(power_value(slope,int(degree)-1,0),
                        power_value(slope,int(degree)-1,width));
  for(size_t i=0;i<n;++i) {
    const double v=power_value(slope,int(degree)-1,extrema[i]);
    lower=std::min(lower,v);
    upper=std::max(upper,v);
  }
  if(!std::isfinite(lower)||!std::isfinite(upper) ||
     ((lower<=0 && upper>=0))) return false;
  const double sign=lower>0 ? 1.0 : -1.0;
  if (direction && direction!=sign) return false;
  direction=sign;
  return true;
}

inline bool monotone_polynomial(double b,double c,double d,double width,double &direction) {
  if(!(width>0.0))return false;
  const double slope0=b, slope1=b+2*c*width+3*d*width*width;
  double lower=std::min(slope0,slope1), upper=std::max(slope0,slope1);
  if (d!=0.0) {
    const double vertex=-c/(3*d);
    if(vertex>0 && vertex<width) {
      const double slope=b+2*c*vertex+3*d*vertex*vertex;
      lower=std::min(lower,slope);
      upper=std::max(upper,slope);
    }
  }
  if(!std::isfinite(lower)||!std::isfinite(upper)||(lower<=0 && upper>=0))
    return false;
  const double sign=(lower>0?1.0:-1.0);
  if(direction && direction!=sign)return false;
  direction=sign;
  return true;
}

template<class Func>
inline double invert(Func forward,double y,double lo,double hi) {
  const double nan=std::numeric_limits<double>::quiet_NaN();
  if(!std::isfinite(y)||!std::isfinite(lo)||!std::isfinite(hi)||!(hi>lo))
    return nan;
  double yl=forward(lo),yr=forward(hi);
  if(!std::isfinite(yl)||!std::isfinite(yr)||yl==yr)return nan;
  const bool growing=yr>yl;
  if((growing&&y<=yl)||(!growing&&y>=yl))return lo;
  if((growing&&y>=yr)||(!growing&&y<=yr))return hi;
  for(int k=0;k<65;++k) {
    const double mid=lo+(hi-lo)*.5;
    const double ym=forward(mid);
    if(!std::isfinite(ym))return nan;
    if((ym<y)==growing)lo=mid;else hi=mid;
  }
  return lo+(hi-lo)*.5;
}

} // namespace segmented
} // namespace calibfit
