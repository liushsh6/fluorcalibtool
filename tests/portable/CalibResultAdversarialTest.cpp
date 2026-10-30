#if defined(NDEBUG)
#error "calibfit portable regression tests require active assertions; build Debug"
#endif

// Protocol-free malformed fitting coefficient and failure-atomicity regression.
#include "../../src/database/calibfit/core/FitResult.hpp"
#include "../../src/database/calibfit/core/Validation.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <limits>

using namespace calibfit;
using core::Domain;
using core::FitResult;
using core::Parameters;

static void rejected_unchanged(FitResult& out,FittingAlgo algo,
                               Domain domain,const Parameters& candidate) {
  const bool wasValid=out.valid();
  const auto oldAlgo=out.algo();
  const auto oldDomain=out.domain();
  const std::array<double,5> oldValues{{out.forward(1.),out.forward(3.25),
                                        out.forward(5.),out.forward(8.),
                                        out.forward(19.)}};
  assert(!FitResult::from_parameters(algo,domain,candidate,out));
  assert(out.valid()==wasValid && out.algo()==oldAlgo);
  assert(out.domain().low==oldDomain.low && out.domain().high==oldDomain.high);
  const std::array<double,5> newValues{{out.forward(1.),out.forward(3.25),
                                        out.forward(5.),out.forward(8.),
                                        out.forward(19.)}};
  for (std::size_t i=0;i<oldValues.size();++i)
    assert((std::isnan(oldValues[i])&&std::isnan(newValues[i]))||
           oldValues[i]==newValues[i]);
}

static void test_scalars() {
  FitResult out;
  Parameters p{};
  p.scalar_count=2;
  p.scalars[0]=2.f;
  p.scalars[1]=3.f;
  const auto original=p;
  assert(FitResult::from_parameters(FittingAlgo::Linear,Domain{0,100},p,out));
  assert(out.valid() && out.forward(3.25)==9.5);
  for(int raw=-20;raw<=30;++raw) {
    if(raw>=1 && raw<=13)continue;
    rejected_unchanged(out,static_cast<FittingAlgo>(raw),Domain{0,100},p);
  }
  rejected_unchanged(out,FittingAlgo::Linear,Domain{100,0},p);
  rejected_unchanged(out,FittingAlgo::Linear,
      Domain{std::numeric_limits<double>::infinity(),100},p);
  rejected_unchanged(out,FittingAlgo::Linear,
      Domain{0,std::numeric_limits<double>::quiet_NaN()},p);
  for(unsigned n:{0u,1u,3u,5u,999999u}) {
    p=original;
    p.scalar_count=n;
    rejected_unchanged(out,FittingAlgo::Linear,Domain{0,100},p);
  }
  p=original;
  p.segment_count=1;
  rejected_unchanged(out,FittingAlgo::Linear,Domain{0,100},p);
  for(float v:{std::numeric_limits<float>::quiet_NaN(),
               std::numeric_limits<float>::infinity(),
               -std::numeric_limits<float>::infinity()}) {
    for(unsigned i=0;i<2;++i) {
      p=original;
      p.scalars[i]=v;
      rejected_unchanged(out,FittingAlgo::Linear,Domain{0,100},p);
    }
  }
  const auto needed=[](int id)->unsigned {
    return id<=4?2u:id<=6?3u:(id==7||id==10)?4u:5u;
  };
  for(int id=1;id<=10;++id) {
    p=original;
    p.scalar_count=needed(id);
    for(unsigned j=0;j<p.scalar_count;++j)p.scalars[j]=float(j+1);
    FitResult candidate;
    assert(FitResult::from_parameters(static_cast<FittingAlgo>(id),
                                      Domain{1,100},p,candidate));
    assert(candidate.valid() && int(candidate.algo())==id);
    p.scalar_count=needed(id)+1;
    rejected_unchanged(out,static_cast<FittingAlgo>(id),Domain{1,100},p);
    p.scalar_count=needed(id);
    p.scalars[needed(id)-1]=std::numeric_limits<float>::quiet_NaN();
    rejected_unchanged(out,static_cast<FittingAlgo>(id),Domain{1,100},p);
  }
}

static Parameters segments(FittingAlgo algo) {
  Parameters p{};
  p.segment_count=2;
  p.degree=2;
  const unsigned n=algo==FittingAlgo::MultiLine?2u:
                   algo==FittingAlgo::SplineCubic?4u:3u;
  p.segments[0].x0=1.f;
  p.segments[1].x0=5.f;
  for(unsigned i=0;i<2;++i) {
    p.segments[i].coefficient_count=n;
    for(unsigned j=0;j<n;++j)p.segments[i].coefficients[j]=float(i+j+1);
  }
  return p;
}

static void test_segments() {
  for(auto algo:{FittingAlgo::MultiLine,FittingAlgo::SplineCubic,
                 FittingAlgo::Poly}) {
    FitResult result;
    const Parameters good=segments(algo);
    assert(FitResult::from_parameters(algo,Domain{1,20},good,result));
    assert(result.valid() && std::isfinite(result.forward(3.25)));
    assert(std::isfinite(result.forward(5)));
    Parameters p=good;
    p.scalar_count=1;
    rejected_unchanged(result,algo,Domain{1,20},p);
    for(unsigned count:{0u,algo==FittingAlgo::SplineCubic?16u:13u,999999u}) {
      p=good;
      p.segment_count=count;
      rejected_unchanged(result,algo,Domain{1,20},p);
    }
    for(unsigned count:{0u,1u,5u,999999u}) {
      p=good;
      if(count==p.segments[0].coefficient_count)continue;
      p.segments[0].coefficient_count=count;
      rejected_unchanged(result,algo,Domain{1,20},p);
    }
    for(float x:{1.f,0.f,std::numeric_limits<float>::quiet_NaN(),
                 std::numeric_limits<float>::infinity()}) {
      p=good;
      p.segments[1].x0=x;
      rejected_unchanged(result,algo,Domain{1,20},p);
    }
    p=good;
    p.segments[0].coefficients[0]=std::numeric_limits<float>::quiet_NaN();
    rejected_unchanged(result,algo,Domain{1,20},p);
    p=good;
    p.segments[1].coefficients[good.segments[1].coefficient_count-1]=
        -std::numeric_limits<float>::infinity();
    rejected_unchanged(result,algo,Domain{1,20},p);
    if(algo==FittingAlgo::Poly) {
      for(unsigned degree:{0u,1u,6u,999999u}) {
        p=good;
        p.degree=degree;
        rejected_unchanged(result,algo,Domain{1,20},p);
      }
      for(unsigned degree=2;degree<=5;++degree) {
        p=good;
        p.degree=degree;
        for(unsigned i=0;i<p.segment_count;++i)
          p.segments[i].coefficient_count=degree+1;
        assert(FitResult::from_parameters(algo,Domain{1,20},p,result));
        assert(std::isfinite(result.forward(3.25)));
      }
    }
  }
}

static void test_forward_overflow_is_nan() {
  // A finite wire coefficient and finite concentration can overflow while
  // evaluating a curve. Such a value is invalid, not an infinite response.
  Parameters p{};
  p.scalar_count=2;
  p.scalars[0]=std::numeric_limits<float>::max();
  p.scalars[1]=1.f;
  FitResult linear;
  assert(FitResult::from_parameters(FittingAlgo::Linear,
      Domain{0.,std::numeric_limits<double>::max()},p,linear));
  assert(std::isfinite(linear.forward(1.)));
  assert(std::isnan(linear.forward(std::numeric_limits<double>::max())));
  assert(std::isnan(linear.forward(std::numeric_limits<double>::infinity())));
  // The inverse must also reject a curve with an infinite endpoint.
  assert(std::isnan(linear.inverse_monotone(5.)));

  // Exponential overflow does not require extreme coefficients.
  p.scalars[0]=1.f;
  p.scalars[1]=1.f;
  FitResult exponential;
  assert(FitResult::from_parameters(FittingAlgo::Exp,
      Domain{0.,1000.},p,exponential));
  assert(std::isfinite(exponential.forward(5.)));
  assert(std::isnan(exponential.forward(1000.)));
  assert(std::isnan(exponential.forward(-std::numeric_limits<double>::infinity())));
}

static void test_input_bounds() {
  std::array<double,16> x{},y{};
  for(unsigned i=0;i<x.size();++i){x[i]=i+1;y[i]=2*x[i];}
  for(unsigned n=0;n<=16;++n) {
    assert(core::valid_samples(x.data(),y.data(),n,0,16));
    if(n<4)assert(!core::valid_samples(x.data(),y.data(),n,4,16));
  }
  // n=17 with 16 entries must be rejected before dereferencing element 16.
  assert(!core::valid_samples(x.data(),y.data(),17,4,16));
  assert(!core::valid_samples(x.data(),y.data(),
                              std::numeric_limits<std::size_t>::max(),4,16));
  assert(!core::valid_samples(nullptr,y.data(),16,4,16));
  assert(!core::valid_samples(x.data(),nullptr,16,4,16));
  x[15]=std::numeric_limits<double>::infinity();
  assert(!core::valid_samples(x.data(),y.data(),16,4,16));
  x[15]=16;
  y[2]=std::numeric_limits<double>::quiet_NaN();
  assert(!core::valid_samples(x.data(),y.data(),16,4,16));
}

int main() {
  static_assert(sizeof(FitResult)<768,"MCU fit snapshot size budget");
  test_scalars();
  test_segments();
  test_forward_overflow_is_nan();
  test_input_bounds();
  return 0;
}
