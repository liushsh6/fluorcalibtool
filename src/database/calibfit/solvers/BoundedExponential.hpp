#pragma once
// Exact 4-by-4 normal-equations path from the legacy Exponential5P fit,
// with fixed-size buffers for up to 16 calibrators. No dynamic allocation.
#include <array>
#include <cmath>
#include <cstddef>
#include "../legacy/Matrix.h"
namespace calibfit { namespace bounded {

inline bool matrix_inv4(double* output,double* matrix) {
  std::array<double,16> l{},u{},li{},ui{};
  // Same operation sequence as legacy matrix_inv() for n=4.
  if(!matrix_lu(l.data(),u.data(),matrix,4)) return false;
  if(!matrix_l_inv(li.data(),l.data(),4)) return false;
  if(!matrix_u_inv(ui.data(),u.data(),4)) return false;
  return matrix_m(output,ui.data(),li.data(),4,4,4);
}

inline bool exponential5p(double* a,int m,double* concentrations,
                          double* responses,int samples) {
  if(!a || !concentrations || !responses ||
     m!=4 || samples<5 || samples>16) return false;
  const int n=samples-1;
  std::array<double,16> validC{},validR{},B{};
  std::array<double,64> A{},At{};
  std::array<double,16> AtA{},matH{};
  std::array<double,4> Atb{},fx{};

  const int inc=(responses[1]-responses[0])*
                 (concentrations[1]-concentrations[0])>0?1:-1;
  a[4]=inc>0?responses[0]:0.5*responses[samples-1];
  for(int i=0;i<n;++i) {
    validC[i]=concentrations[i+1];
    validR[i]=responses[i+1];
  }

  for(int i=0;i<n;++i) {
    const double temp=log(validC[i]);
    A[4*i+0]=1;
    A[4*i+1]=temp;
    A[4*i+2]=temp*temp;
    A[4*i+3]=temp*temp*temp;
    if((validR[i]-a[4])<=0 || !std::isfinite(temp)) return false;
    B[i]=log(validR[i]-a[4]);
  }

  if(!matrix_t(At.data(),A.data(),n,4)) return false;
  if(!matrix_m(AtA.data(),At.data(),A.data(),4,4,n)) return false;
  if(!matrix_m(Atb.data(),At.data(),B.data(),4,1,n)) return false;
  if(!matrix_inv4(matH.data(),AtA.data())) return false;
  if(!matrix_m(fx.data(),matH.data(),Atb.data(),4,1,4)) return false;
  a[0]=exp(fx[0]);
  a[1]=fx[1];
  a[2]=fx[2];
  a[3]=fx[3];
  return true;
}

} } // namespace calibfit::bounded
