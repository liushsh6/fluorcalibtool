#include "database/calibfit/iface/ModelFactory.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <memory>

// Compile this same source against the exact pre-refactor baseline and head.
using namespace calibfit;
static const std::array<double,8> kX{{1.,2.,4.,8.,16.,32.,64.,128.}};
static double reference(FittingAlgo algo,double x) {
  const double l=std::log(x),p=std::pow(x,1.2);
  switch(algo) {
    case FittingAlgo::Linear: return 4.+1.2*x;
    case FittingAlgo::Log: return 3.+2.*l;
    case FittingAlgo::Exp: return 2.*std::exp(.012*x);
    case FittingAlgo::Power: return 3.*std::pow(x,.6);
    case FittingAlgo::Hill: return 160.*std::pow(x,1.4)/
                                    (std::pow(20.,1.4)+std::pow(x,1.4));
    case FittingAlgo::Logist3P: return 180./(1.+5.*std::exp(-.045*x));
    case FittingAlgo::Logist4P: return 4.+146./(1.+std::pow(x/20.,1.5));
    case FittingAlgo::Logist5P: return 4.+150./(1.+std::exp(-(-2.+l+.01*x)));
    case FittingAlgo::Exp5P: return 2.+1.2*std::exp(.7*l+.02*l*l+.002*l*l*l);
    case FittingAlgo::MMF: return (500.+150.*p)/(100.+p);
    case FittingAlgo::SplineCubic: return 3.+2.*x;
    case FittingAlgo::MultiLine:
      return 4.+x+.5*std::max(0.,x-8.)+.2*std::max(0.,x-32.);
    case FittingAlgo::Poly:
      return 2.+.5*x+.001*x*x+.0004*std::pow(std::max(0.,x-8.),2.)+
             .0002*std::pow(std::max(0.,x-32.),2.);
  }
  return std::numeric_limits<double>::quiet_NaN();
}
int main() {
  for(int type=1;type<=13;++type) {
    const auto algo=static_cast<FittingAlgo>(type);
    for(int v=0;v<5;++v) {
      std::unique_ptr<ICalibModel> model;
      if(!ModelFactory::create_unique(model,algo)) return 2;
      model->set_linear_domain(1.,128.);
      if(algo==FittingAlgo::SplineCubic ||
         algo==FittingAlgo::MultiLine || algo==FittingAlgo::Poly) {
        const double knots[]{8.,32.};
        if(!model->configure_breakpoints(knots,2)) return 3;
      }
      if(!model->configure_polynomial_degree(2)) return 4;
      std::array<double,8> y{};
      for(std::size_t i=0;i<kX.size();++i) {
        const double ideal=reference(algo,kX[i]);
        const double ripple=double(int((i*13+v*7)%7)-3);
        y[i]=v==0?ideal :
             v==1?ideal*(1.+.0004*ripple) :
             v==2?ideal+.02*ripple :
             v==3?ideal*(1.+.002*ripple) :
                  ideal+.01*double(i);
      }
      const bool ok=model->fit(kX.data(),y.data(),y.size());
      std::printf("algo=%d variant=%d success=%d",type,v,int(ok));
      if(ok) {
        std::array<std::uint8_t,4096> out{};
        std::size_t n=0;
        if(!model->serialize(out.data(),out.size(),&n) || n>out.size())
          return 5;
        std::printf(" proto=");
        for(std::size_t i=0;i<n;++i) std::printf("%02x",unsigned(out[i]));
        std::printf(" evaluate=");
        for(const double x : kX)
          std::printf("%a;",model->forward(x));
      }
      std::printf("\n");
    }
  }

  // Deterministic broader characterization: 13 models x 48 scenarios.
  // Use valid, finite sample points; all failure states and coefficients
  // must remain equal to the original implementation, not just pass an RMSE.
  std::uint32_t state=0x50c43a91u;
  const auto random32=[&state]() -> std::uint32_t {
    state ^= state<<13;
    state ^= state>>17;
    state ^= state<<5;
    return state;
  };
  for(int type=1;type<=13;++type) {
    const auto algo=static_cast<FittingAlgo>(type);
    for(int trial=0;trial<48;++trial) {
      const std::size_t n=5+(random32()%12);  // 5..16 valid points.
      const double step=(.25+double(random32()%100u)/45.)/
                        (trial%9==0?8.:1.);
      std::array<double,16> xs{},ys{};
      for(std::size_t i=0;i<n;++i) {
        xs[i]=(i+1)*step;
        const double ideal=reference(algo,xs[i]);
        const double ripple=double(int(random32()%19u)-9);
        const double noise=(trial%5==0?.0001:
                            trial%5==1?.001:
                            trial%5==2?.01:
                            trial%5==3?.003:.0);
        ys[i]=ideal*(1.+noise*ripple/9.);
        if(trial%7==0) ys[i]+=noise*ripple;
        if(trial%11==0) ys[i]=ideal;  // Include exact synthetic curve.
      }
      std::unique_ptr<ICalibModel> m;
      if(!ModelFactory::create_unique(m,algo)) return 6;
      m->set_linear_domain(xs[0],xs[n-1]);
      if(type>=11) {
        const double cuts[]{xs[n/3],xs[2*n/3]};
        if(!m->configure_breakpoints(cuts,2)) return 7;
      }
      const unsigned degree=type==13?2u+unsigned(trial%4):2u;
      if(!m->configure_polynomial_degree(degree)) return 8;
      const bool success=m->fit(xs.data(),ys.data(),n);
      std::printf("stress=%d/%d n=%zu fit=%d",type,trial,n,int(success));
      if(success) {
        std::array<std::uint8_t,4096> out{};
        std::size_t len=0;
        if(!m->serialize(out.data(),out.size(),&len) || len>out.size())
          return 9;
        std::printf(" params=");
        for(std::size_t i=0;i<len;++i)
          std::printf("%02x",unsigned(out[i]));
        std::printf(" values=");
        for(std::size_t i=0;i<n;++i)
          std::printf("%a;",m->forward(xs[i]));
      }
      std::printf("\n");
    }
  }
  return 0;
}
