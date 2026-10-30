#if defined(NDEBUG)
#error "calibfit portable regression tests require active assertions; build Debug"
#endif

#define CALIBFIT_NO_WIRE 1
#define CALIBFIT_STATIC_ONLY 1
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <limits>
#include "database/calibfit/models/1.LinearModel.hpp"
#include "database/calibfit/models/2.LogModel.hpp"
#include "database/calibfit/models/3.ExpModel.hpp"
#include "database/calibfit/models/4.PowerModel.hpp"
#include "database/calibfit/models/5.HillModel.hpp"
#include "database/calibfit/models/6.Logist3PModel.hpp"
#include "database/calibfit/models/7.Logist4PModel.hpp"
#include "database/calibfit/models/8.Logist5PModel.hpp"
#include "database/calibfit/models/9.Exp5PModel.hpp"
#include "database/calibfit/models/10.MMFModel.hpp"
#include "database/calibfit/models/11.SplineCubicModel.hpp"
#include "database/calibfit/models/12.MultiLineModel.hpp"
#include "database/calibfit/models/13.PolyModel.hpp"
#include "database/calibfit/iface/ModelFactory.hpp"

// The allocation counter measures only the fit call, not C++ startup.
// Detect hidden std::vector/new[] use in the legacy nonlinear fitter.
static std::size_t g_allocation_calls=0;
void* operator new(std::size_t n) {
  ++g_allocation_calls;
  void* ptr=std::malloc(n==0?1:n);
  if(!ptr) std::abort();
  return ptr;
}
void* operator new[](std::size_t n) {
  ++g_allocation_calls;
  void* ptr=std::malloc(n==0?1:n);
  if(!ptr) std::abort();
  return ptr;
}
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr,std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr,std::size_t) noexcept { std::free(ptr); }

using namespace calibfit;

static bool same_value(double a,double b) {
  return a==b || (std::isnan(a)&&std::isnan(b));
}
static constexpr std::array<double,8> x{{1,2,4,8,16,32,64,128}};
double expected(FittingAlgo a,double v) {
  const double l=std::log(v),p=std::pow(v,1.2);
  switch(a) {
   case FittingAlgo::Linear:return 4+1.2*v;
   case FittingAlgo::Log:return 3+2*l;
   case FittingAlgo::Exp:return 2*std::exp(.012*v);
   case FittingAlgo::Power:return 3*std::pow(v,.6);
   case FittingAlgo::Hill:return 160*std::pow(v,1.4)/(std::pow(20.,1.4)+std::pow(v,1.4));
   case FittingAlgo::Logist3P:return 180/(1+5*std::exp(-.045*v));
   case FittingAlgo::Logist4P:return 4+146/(1+std::pow(v/20,1.5));
   case FittingAlgo::Logist5P:return 4+150/(1+std::exp(-(-2+l+.01*v)));
   case FittingAlgo::Exp5P:return 2+1.2*std::exp(.7*l+.02*l*l+.002*l*l*l);
   case FittingAlgo::MMF:return (500+150*p)/(100+p);
   case FittingAlgo::SplineCubic:return 3+2*v;
   case FittingAlgo::MultiLine:return 4+v+.5*std::max(0.,v-8.)+.2*std::max(0.,v-32.);
   case FittingAlgo::Poly:return 2+.5*v+.001*v*v+
          .0004*std::pow(std::max(0.,v-8.),2.)+.0002*std::pow(std::max(0.,v-32.),2.);
  }
  return std::numeric_limits<double>::quiet_NaN();
}
template<class Model> void test(FittingAlgo algo,double tolerance,bool segmented=false) {
  Model model;
  model.set_linear_domain(1,128);
  const double knots[]{8,32};
  if(segmented) assert(model.configure_breakpoints(knots,2));
  const auto snapshot=[&]() {
    return std::array<double,4>{{model.forward(1.),model.forward(8.),
                                  model.forward(32.),model.forward(128.)}};
  };
  const auto state_unchanged=[&](const std::array<double,4>& before) {
    const auto after=snapshot();
    for(std::size_t i=0;i<before.size();++i)
      if(!same_value(before[i],after[i]))return false;
    return true;
  };
  std::array<double,8> y{};
  for(std::size_t i=0;i<x.size();++i)y[i]=expected(algo,x[i]);
  const std::size_t before=g_allocation_calls;
  assert(model.fit(x.data(),y.data(),x.size()));
  {
    if(g_allocation_calls!=before) {
      std::fprintf(stderr,
        "Model %d allocated %zu times while fitting.\\n",
        int(algo),g_allocation_calls-before);
      std::abort();
    }
  }
  double sse=0.,scale=0.;
  for(std::size_t i=0;i<x.size();++i) {
    const double actual=model.forward(x[i]);
    assert(std::isfinite(actual));
    sse+=std::pow(actual-y[i],2.);
    scale=std::max(scale,std::abs(y[i]));
  }
  const double rel=std::sqrt(sse/double(x.size()))/std::max(1.,scale);
  if(rel>=tolerance) {
    std::fprintf(stderr,"Pure model %d failed: RMSE=%g threshold=%g\n",int(algo),rel,tolerance);
    std::abort();
  }
  // Evaluation is called frequently on the embedded target and must not
  // allocate through C++ new/new[] either.
  const std::size_t beforeEval=g_allocation_calls;
  const double fittedY=model.forward(8.);
  volatile double inverseResult=model.inverse(fittedY);
  (void)inverseResult;
  if(g_allocation_calls!=beforeEval) {
    std::fprintf(stderr,"Model %d allocated during forward/inverse evaluation.\n",
                 int(algo));
    std::abort();
  }
  // Largest supported input, including both manually selected knots.
  // Count allocations for both successful and failed fits.
  constexpr std::array<double,16> dense{{
    1.,2.,3.,4.,5.,6.,7.,8.,12.,16.,24.,32.,48.,64.,96.,128.
  }};
  std::array<double,16> expectedDense{};
  for(std::size_t i=0;i<dense.size();++i)
    expectedDense[i]=expected(algo,dense[i]);
  const std::size_t beforeDense=g_allocation_calls;
  const bool denseFitted=model.fit(dense.data(),expectedDense.data(),dense.size());
  if(g_allocation_calls!=beforeDense) {
    std::fprintf(stderr,
      "Model %d allocated %zu times during 16-point fitting.\\n",
      int(algo),g_allocation_calls-beforeDense);
    std::abort();
  }
  if(!denseFitted) {
    std::fprintf(stderr,"Model %d rejected valid 16-point fixture.\n",int(algo));
    std::abort();
  }
  const std::size_t beforeDenseEval=g_allocation_calls;
  double denseSse=0.,denseScale=0.;
  for(std::size_t i=0;i<dense.size();++i) {
    const double actual=model.forward(dense[i]);
    if(!std::isfinite(actual)) {
      std::fprintf(stderr,"Model %d returned nonfinite 16-point evaluation.\n",int(algo));
      std::abort();
    }
    denseSse+=std::pow(actual-expectedDense[i],2.);
    denseScale=std::max(denseScale,std::abs(expectedDense[i]));
  }
  if(g_allocation_calls!=beforeDenseEval) {
    std::fprintf(stderr,"Model %d allocated during 16-point forward evaluation.\n",
                 int(algo));
    std::abort();
  }
  const double denseRel=std::sqrt(denseSse/double(dense.size()))/
                        std::max(1.,denseScale);
  if(!(denseRel<tolerance)) {
    std::fprintf(stderr,"Model %d 16-point relative RMSE=%g, limit=%g\n",
                 int(algo),denseRel,tolerance);
    std::abort();
  }
  // Every supported point count, including underdetermined configurations,
  // must stay heap-free. A failed fit is legitimate for some point counts,
  // but below-minimum data must never be accepted.
  for(std::size_t count=0;count<=dense.size();++count) {
    const auto stateBefore=snapshot();
    const std::size_t beforeCount=g_allocation_calls;
    const bool fitted=model.fit(dense.data(),expectedDense.data(),count);
    if(g_allocation_calls!=beforeCount) {
      std::fprintf(stderr,"Model %d allocated during %zu-point fit.\\n",
                   int(algo),count);
      std::abort();
    }
    if(count<model.min_points()&&fitted) {
      std::fprintf(stderr,"Model %d accepted %zu points below its minimum.\\n",
                   int(algo),count);
      std::abort();
    }
    if(!fitted&&!state_unchanged(stateBefore)) {
      std::fprintf(stderr,"Model %d changed state after rejected %zu-point fit.\\n",
                   int(algo),count);
      std::abort();
    }
  }
  // Reject invalid buffers and nonfinite calibrators without allocation
  // or losing the last accepted coefficient state.
  auto rejects_without_allocation=[&](const double *xp,const double *yp,
                                      std::size_t count) {
    const auto stateBefore=snapshot();
    const std::size_t beforeInvalid=g_allocation_calls;
    const bool accepted=model.fit(xp,yp,count);
    if(accepted||g_allocation_calls!=beforeInvalid) {
      std::fprintf(stderr,
        "Model %d accepted or allocated for invalid %zu-point fit.\\n",
        int(algo),count);
      std::abort();
    }
    if(!state_unchanged(stateBefore)) {
      std::fprintf(stderr,"Model %d changed state after invalid fit.\\n",
                   int(algo));
      std::abort();
    }
  };
  rejects_without_allocation(nullptr,expectedDense.data(),dense.size());
  rejects_without_allocation(dense.data(),nullptr,dense.size());
  // With n>16, valid_samples must reject before dereferencing either input.
  rejects_without_allocation(dense.data(),expectedDense.data(),17);
  rejects_without_allocation(dense.data(),expectedDense.data(),
                             std::numeric_limits<std::size_t>::max());
  auto invalidY=expectedDense;
  invalidY[4]=std::numeric_limits<double>::quiet_NaN();
  rejects_without_allocation(dense.data(),invalidY.data(),dense.size());
  invalidY[4]=std::numeric_limits<double>::infinity();
  rejects_without_allocation(dense.data(),invalidY.data(),dense.size());
  auto invalidX=dense;
  invalidX[3]=-std::numeric_limits<double>::infinity();
  rejects_without_allocation(invalidX.data(),expectedDense.data(),dense.size());
}
int main() {
  static_assert(sizeof(calibfit::Storage)<2048,
                "Single-slot embedded calibration factory exceeds 2 KiB");
  // Exercise repeated in-place construction and typed destruction of every
  // model without allocating heap memory or loading any protobuf headers.
  for(int id=1;id<=13;++id) {
    const auto algo=static_cast<calibfit::FittingAlgo>(id);
    for(int i=0;i<12;++i) {
      calibfit::Storage slot{};
      calibfit::ICalibModel* model=nullptr;
      const std::size_t beforeLifecycle=g_allocation_calls;
      // Nonzero byte count without a byte buffer must never be treated
      // as a successful empty/default model construction.
      assert(!calibfit::ModelFactory::create_inplace(
          slot,model,algo,static_cast<const uint8_t*>(nullptr),1));
      assert(model==nullptr);
      assert(calibfit::ModelFactory::create_inplace(slot,model,algo));
      assert(model!=nullptr && model->algo()==algo);
      calibfit::ModelFactory::destroy_inplace(model);
      assert(model==nullptr);
      if(g_allocation_calls!=beforeLifecycle) {
        std::fprintf(stderr,
          "Model %d allocated during in-place factory lifecycle.\n",id);
        std::abort();
      }
    }
  }
  test<LinearModel>(FittingAlgo::Linear,.0001);
  test<LogModel>(FittingAlgo::Log,.0001);
  test<ExpModel>(FittingAlgo::Exp,.0001);
  test<PowerModel>(FittingAlgo::Power,.0001);
  test<HillModel>(FittingAlgo::Hill,.04);
  test<Logist3PModel>(FittingAlgo::Logist3P,.08);
  test<Logist4PModel>(FittingAlgo::Logist4P,.08);
  test<Logist5PModel>(FittingAlgo::Logist5P,.12);
  test<Exp5PModel>(FittingAlgo::Exp5P,.12);
  test<MMFModel>(FittingAlgo::MMF,.08);
  test<SplineCubicModel>(FittingAlgo::SplineCubic,.001,true);
  test<MultiLineModel>(FittingAlgo::MultiLine,.001,true);
  test<PolyModel>(FittingAlgo::Poly,.001,true);
  return 0;
}
