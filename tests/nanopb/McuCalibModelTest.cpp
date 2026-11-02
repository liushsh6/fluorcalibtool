#if defined(NDEBUG)
#error "MCU model regression requires active assert checks; disable NDEBUG"
#endif

#include "database/calibfit/iface/ModelAdapters.hpp"
#include "database/calibfit/codec/FitResultCodec.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
static_assert(sizeof(calibfit::McuModelAdapter)<4096,
              "MCU calibration adapter exceeds the 4 KiB object-size budget");

namespace {

fluor_Fitting goldenFixture(int algo) {
  fluor_Fitting f{};
  f.method=algo;
  f.lineMin=10.f;
  f.lineMax=100.f;
  using calibfit::FittingAlgo;
  switch (static_cast<FittingAlgo>(algo)) {
  case FittingAlgo::Linear:
    f.which_params=fluor_Fitting_linear_tag;
    f.params.linear.k=2.f; f.params.linear.b=3.f; break;
  case FittingAlgo::Log:
    f.which_params=fluor_Fitting_log_tag;
    f.params.log.b=1.f; break;
  case FittingAlgo::Exp:
    f.which_params=fluor_Fitting_exp_tag;
    f.params.exp.a=1.f; f.params.exp.b=1.f; break;
  case FittingAlgo::Power:
    f.which_params=fluor_Fitting_power_tag;
    f.params.power.a=1.f; f.params.power.b=2.f; break;
  case FittingAlgo::Hill:
    f.which_params=fluor_Fitting_hill_tag;
    f.params.hill.a=100.f; f.params.hill.b=1.f; f.params.hill.c=50.f; break;
  case FittingAlgo::Logist3P:
    f.which_params=fluor_Fitting_logist3p_tag;
    f.params.logist3p.a=100.f; f.params.logist3p.b=1.f;
    f.params.logist3p.c=1.f/64.f; break;
  case FittingAlgo::Logist4P:
    f.which_params=fluor_Fitting_logist4p_tag;
    f.params.logist4p.a=101.f; f.params.logist4p.b=50.f;
    f.params.logist4p.c=1.f; f.params.logist4p.d=1.f; break;
  case FittingAlgo::Logist5P:
    f.which_params=fluor_Fitting_logist5p_tag;
    f.params.logist5p.k=100.f; f.params.logist5p.b=1.f;
    f.params.logist5p.r=1.f; break;
  case FittingAlgo::Exp5P:
    f.which_params=fluor_Fitting_exp5p_tag;
    f.params.exp5p.a=1.f; f.params.exp5p.b=1.f; break;
  case FittingAlgo::MMF:
    f.which_params=fluor_Fitting_mmf_tag;
    f.params.mmf.a=1.f; f.params.mmf.b=50.f;
    f.params.mmf.c=101.f; f.params.mmf.d=1.f; break;
  case FittingAlgo::SplineCubic:
    f.which_params=fluor_Fitting_spline_tag;
    f.params.spline.segs_count=3;
    for (int i=0;i<3;++i) {
      const float x0=10.f+30.f*i;
      f.params.spline.segs[i].x0=x0;
      f.params.spline.segs[i].c=x0;
      f.params.spline.segs[i].b=1.f;
    }
    break;
  case FittingAlgo::MultiLine:
    f.which_params=fluor_Fitting_multiline_tag;
    f.params.multiline.segs_count=3;
    for (int i=0;i<3;++i) {
      f.params.multiline.segs[i].x0=10.f+30.f*i;
      f.params.multiline.segs[i].k=1.f;
    }
    break;
  case FittingAlgo::Poly:
    f.which_params=fluor_Fitting_poly_tag;
    f.params.poly.degree=2;
    f.params.poly.segs_count=1;
    f.params.poly.segs[0].x0=10.f;
    f.params.poly.segs[0].coeffs_count=3;
    f.params.poly.segs[0].coeffs[0]=100.f;
    f.params.poly.segs[0].coeffs[1]=20.f;
    f.params.poly.segs[0].coeffs[2]=1.f;
    break;
  }
  return f;
}

double goldenResponse(int id,double x) {
  using calibfit::FittingAlgo;
  switch (static_cast<FittingAlgo>(id)) {
  case FittingAlgo::Linear: return 2*x+3;
  case FittingAlgo::Log: return std::log(x);
  case FittingAlgo::Exp: return std::exp(x);
  case FittingAlgo::Power: case FittingAlgo::Poly: return x*x;
  case FittingAlgo::Hill: return 100*x/(50+x);
  case FittingAlgo::Logist3P: return 100/(1+std::exp(-x/64));
  case FittingAlgo::Logist4P: return 1+100/(1+x/50);
  case FittingAlgo::Logist5P: return 1+100*x/(1+x);
  case FittingAlgo::MMF: return (50+101*x)/(50+x);
  case FittingAlgo::Exp5P: case FittingAlgo::SplineCubic:
  case FittingAlgo::MultiLine: return x;
  }
  return std::numeric_limits<double>::quiet_NaN();
}

void testAllThirteenModelVectors() {
  using calibfit::FittingAlgo;
  for (int id=1;id<=13;++id) {
    const auto proto=goldenFixture(id);
    calibfit::McuModelAdapter adapter;
    assert(adapter.createFromProto(proto));
    calibfit::core::FitResult independent;
    assert(calibfit::codec::decode_fit_result(proto,independent));
    assert(independent.valid());
    calibfit::core::FitResult adapterResult;
    assert(adapter.result(adapterResult));
    assert(std::abs(adapterResult.forward(50.)-independent.forward(50.)) <
           0.0001*std::max(1.,std::abs(independent.forward(50.))));
    fluor_Fitting newWire{};
    assert(calibfit::codec::encode_fit_result(independent,newWire));
    assert(newWire.which_params==proto.which_params);
    uint8_t original[calibfit::Limits::max_proto_bytes]{};
    uint8_t reencoded[calibfit::Limits::max_proto_bytes]{};
    pb_ostream_t originalStream=pb_ostream_from_buffer(original,sizeof(original));
    pb_ostream_t reencodedStream=pb_ostream_from_buffer(reencoded,sizeof(reencoded));
    assert(pb_encode(&originalStream,fluor_Fitting_fields,&proto));
    assert(pb_encode(&reencodedStream,fluor_Fitting_fields,&newWire));
    assert(originalStream.bytes_written==reencodedStream.bytes_written);
    assert(std::memcmp(original,reencoded,originalStream.bytes_written)==0);
    calibfit::core::FitResult recovered;
    assert(calibfit::codec::decode_fit_result(newWire,recovered));
    for (double x : {10.,25.,50.,75.,100.}) {
      const double expected=goldenResponse(id,x);
      const double actual=adapter.forward(x);
      assert(std::isfinite(actual));
      assert(std::abs(recovered.forward(x)-independent.forward(x)) <
             0.0001*std::max(1.,std::abs(actual)));
      assert(std::abs(actual-independent.forward(x)) <
             0.0001*std::max(1.,std::abs(actual)));
      assert(std::abs(actual-expected) <
             0.0001*std::max(1.,std::abs(expected)));
      const double recovered=adapter.inverse(expected);
      assert(std::isfinite(recovered));
      assert(std::abs(recovered-x)<0.002);
    }
    // A failed switch to a different model must restore the exact
    // previously accepted wire parameters. Exercise ALL 13 model types,
    // including segmented coefficient storage and nonlinear parameters.
    fluor_Fitting prior{};
    assert(adapter.toProto(prior));
    const double priorResponse=adapter.forward(50.);
    const double priorConcentration=adapter.inverse(priorResponse);
    const std::array<double,3> trialX{{0.,1.,2.}};
    const std::array<double,3> trialY{{1.,2.,3.}};
    // Spline needs >=4 samples. For the spline's own prior model,
    // choose Log, which rejects the zero concentration.
    const auto candidate=(id==int(FittingAlgo::SplineCubic))
        ? FittingAlgo::Log : FittingAlgo::SplineCubic;
    assert(!adapter.fit(candidate,
        reinterpret_cast<const uint8_t*>(trialX.data()),
        reinterpret_cast<const uint8_t*>(trialY.data()),trialX.size()));
    assert(adapter.algo()==static_cast<FittingAlgo>(id));
    assert(adapter.forward(50.)==priorResponse);
    assert(adapter.inverse(priorResponse)==priorConcentration);
    fluor_Fitting recoveredWire{};
    assert(adapter.toProto(recoveredWire));
    uint8_t priorBytes[2048]{}, recoveredBytes[2048]{};
    pb_ostream_t priorOs=pb_ostream_from_buffer(priorBytes,sizeof(priorBytes));
    pb_ostream_t recoveredOs=pb_ostream_from_buffer(
        recoveredBytes,sizeof(recoveredBytes));
    assert(pb_encode(&priorOs,fluor_Fitting_fields,&prior));
    assert(pb_encode(&recoveredOs,fluor_Fitting_fields,&recoveredWire));
    assert(priorOs.bytes_written==recoveredOs.bytes_written);
    assert(std::memcmp(priorBytes,recoveredBytes,priorOs.bytes_written)==0);

    fluor_Fitting roundtripped{};
    assert(adapter.toProto(roundtripped));
    assert(roundtripped.method==id);
    assert(roundtripped.which_params==proto.which_params);
    calibfit::McuModelAdapter restored;
    assert(restored.createFromProto(roundtripped));
    assert(std::abs(restored.forward(50.)-adapter.forward(50.)) <
           0.0001*std::max(1.,std::abs(adapter.forward(50.))));
  }
}

void testRejectCorruptedWireParameters() {
  const float nan=std::numeric_limits<float>::quiet_NaN();
  const float inf=std::numeric_limits<float>::infinity();
  for (int id=1;id<=13;++id) {
    const auto original=goldenFixture(id);
    calibfit::McuModelAdapter m;
    calibfit::McuModelAdapter accepted;
    assert(accepted.createFromProto(original));
    const double acceptedResponse=accepted.forward(50.);
    assert(std::isfinite(acceptedResponse));
    for (float invalid : {nan,inf,-inf}) {
      assert(m.createFromProto(original));
      auto bad=original;
      bad.lineMin=invalid;
      assert(!m.createFromProto(bad));
      assert(m.forward(50.)==acceptedResponse);

      assert(m.createFromProto(original));
      bad=original;
      bad.lineMax=invalid;
      assert(!m.createFromProto(bad));
      assert(m.forward(50.)==acceptedResponse);
    }
    assert(m.createFromProto(original));
    auto reversed=original;
    reversed.lineMin=reversed.lineMax+1.f;
    assert(!m.createFromProto(reversed));
    assert(m.forward(50.)==acceptedResponse);

    assert(m.createFromProto(original));
    auto bad=original;
    switch(static_cast<calibfit::FittingAlgo>(id)) {
      case calibfit::FittingAlgo::Linear: bad.params.linear.k=nan; break;
      case calibfit::FittingAlgo::Log: bad.params.log.a=nan; break;
      case calibfit::FittingAlgo::Exp: bad.params.exp.a=nan; break;
      case calibfit::FittingAlgo::Power: bad.params.power.a=nan; break;
      case calibfit::FittingAlgo::Hill: bad.params.hill.a=nan; break;
      case calibfit::FittingAlgo::Logist3P: bad.params.logist3p.a=nan; break;
      case calibfit::FittingAlgo::Logist4P: bad.params.logist4p.a=nan; break;
      case calibfit::FittingAlgo::Logist5P: bad.params.logist5p.k=nan; break;
      case calibfit::FittingAlgo::Exp5P: bad.params.exp5p.a=nan; break;
      case calibfit::FittingAlgo::MMF: bad.params.mmf.a=nan; break;
      case calibfit::FittingAlgo::SplineCubic:
        bad.params.spline.segs[0].b=nan; break;
      case calibfit::FittingAlgo::MultiLine:
        bad.params.multiline.segs[0].k=nan; break;
      case calibfit::FittingAlgo::Poly:
        bad.params.poly.segs[0].coeffs[0]=nan; break;
    }
    assert(!m.createFromProto(bad));
    assert(m.forward(50.)==acceptedResponse);

    if(id>=11) {
      assert(m.createFromProto(original));
      bad=original;
      if(id==11) bad.params.spline.segs_count=16;
      else if(id==12) bad.params.multiline.segs_count=13;
      else bad.params.poly.segs_count=13;
      assert(!m.createFromProto(bad));
      assert(m.forward(50.)==acceptedResponse);
    }
  }

  // A valid replacement still installs its new coefficients after rejected
  // inbound payloads, including when the algorithm itself changes.
  calibfit::McuModelAdapter adapter;
  auto prior=goldenFixture(int(calibfit::FittingAlgo::Linear));
  assert(adapter.createFromProto(prior));
  auto invalid=prior;
  invalid.lineMax=std::numeric_limits<float>::quiet_NaN();
  assert(!adapter.createFromProto(invalid));
  assert(adapter.algo()==calibfit::FittingAlgo::Linear);
  assert(adapter.forward(50.)==103.);
  auto replacement=goldenFixture(int(calibfit::FittingAlgo::Log));
  assert(adapter.createFromProto(replacement));
  assert(adapter.algo()==calibfit::FittingAlgo::Log);
  assert(std::abs(adapter.forward(50.)-std::log(50.))<1e-5);
}

void testLoadedPiecewiseRetainsRefitConfiguration() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  // A round-tripped fitted model has more than its coefficient bytes:
  // subsequent re-fit must reuse the manual boundaries and Poly degree.
  const std::array<double,16> x{{10.,15.,20.,25.,30.,35.,40.,45.,
                                  50.,55.,60.,65.,70.,80.,90.,100.}};
  std::array<double,16> y{};
  for (std::size_t i=0;i<x.size();++i) y[i]=2.*x[i]+3.;
  for (auto algo:{FittingAlgo::SplineCubic,FittingAlgo::MultiLine,
                 FittingAlgo::Poly}) {
    auto saved=goldenFixture(int(algo));
    if (algo==FittingAlgo::Poly) {
      saved.params.poly.degree=5;
      saved.params.poly.segs_count=3;
      for (int i=0;i<3;++i) {
        auto& seg=saved.params.poly.segs[i];
        seg.x0=10.f+30.f*i;
        seg.coeffs_count=6;
        for (int j=0;j<6;++j)seg.coeffs[j]=0.f;
        seg.coeffs[0]=2.f*seg.x0+3.f;
        seg.coeffs[1]=2.f;
      }
    }
    for (bool afterRollback:{false,true}) {
      McuModelAdapter model;
      assert(model.createFromProto(saved));
      if (afterRollback) {
        // Replacement fails after destroying the candidate storage slot.
        // Restoring the saved model must also restore its fit settings.
        const std::array<double,3> badX{{0.,1.,2.}},badY{{1.,2.,3.}};
        assert(!model.fit(FittingAlgo::Log,
            reinterpret_cast<const uint8_t*>(badX.data()),
            reinterpret_cast<const uint8_t*>(badY.data()),badX.size()));
        assert(model.algo()==algo);
      }
      assert(model.fit(algo,
          reinterpret_cast<const uint8_t*>(x.data()),
          reinterpret_cast<const uint8_t*>(y.data()),x.size()));
      fluor_Fitting fitted{};
      assert(model.toProto(fitted));
      assert(fitted.method==int(algo));
      if (algo==FittingAlgo::SplineCubic) {
        assert(fitted.params.spline.segs_count==3);
        assert(fitted.params.spline.segs[1].x0==40.f);
        assert(fitted.params.spline.segs[2].x0==70.f);
      } else if (algo==FittingAlgo::MultiLine) {
        assert(fitted.params.multiline.segs_count==3);
        assert(fitted.params.multiline.segs[1].x0==40.f);
        assert(fitted.params.multiline.segs[2].x0==70.f);
      } else {
        assert(fitted.params.poly.degree==5);
        assert(fitted.params.poly.segs_count==3);
        assert(fitted.params.poly.segs[1].x0==40.f);
        assert(fitted.params.poly.segs[2].x0==70.f);
      }
    }
  }
}

void testMaximalPiecewiseRollback() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  // Exercise the fixed 512-byte snapshot at supported maximum segment
  // counts. These are valid coefficient structures, independent of fit.
  for (auto algorithm : {FittingAlgo::SplineCubic,
                         FittingAlgo::MultiLine,FittingAlgo::Poly}) {
    fluor_Fitting fixture{};
    fixture.method=static_cast<int>(algorithm);
    fixture.lineMin=1.f; fixture.lineMax=100.f;
    const unsigned count=algorithm==FittingAlgo::SplineCubic ? 15u : 12u;
    if (algorithm==FittingAlgo::SplineCubic) {
      fixture.which_params=fluor_Fitting_spline_tag;
      fixture.params.spline.segs_count=count;
      for (unsigned i=0;i<count;++i) {
        auto& s=fixture.params.spline.segs[i];
        s.x0=1.f+6.f*i; s.c=2.f+float(i); s.b=1.f;
      }
    } else if (algorithm==FittingAlgo::MultiLine) {
      fixture.which_params=fluor_Fitting_multiline_tag;
      fixture.params.multiline.segs_count=count;
      for (unsigned i=0;i<count;++i) {
        auto& s=fixture.params.multiline.segs[i];
        s.x0=1.f+7.f*i; s.k=1.f; s.b=float(i);
      }
    } else {
      fixture.which_params=fluor_Fitting_poly_tag;
      fixture.params.poly.degree=5;
      fixture.params.poly.segs_count=count;
      for (unsigned i=0;i<count;++i) {
        auto& s=fixture.params.poly.segs[i];
        s.x0=1.f+7.f*i;
        s.coeffs_count=6;
        s.coeffs[0]=float(i); s.coeffs[1]=1.f;
      }
    }
    McuModelAdapter adapter;
    assert(adapter.createFromProto(fixture));
    fluor_Fitting before{},after{};
    assert(adapter.toProto(before));
    const double expected=adapter.forward(50.);
    const std::array<double,3> x{{0.,1.,2.}}, y{{1.,2.,3.}};
    // Log rejects x=0 and cannot replace the previous valid fit.
    assert(!adapter.fit(FittingAlgo::Log,
        reinterpret_cast<const uint8_t*>(x.data()),
        reinterpret_cast<const uint8_t*>(y.data()),x.size()));
    assert(adapter.algo()==algorithm);
    assert(adapter.forward(50.)==expected);
    assert(adapter.toProto(after));
    uint8_t bytesA[1024]{},bytesB[1024]{};
    auto streamA=pb_ostream_from_buffer(bytesA,sizeof(bytesA));
    auto streamB=pb_ostream_from_buffer(bytesB,sizeof(bytesB));
    assert(pb_encode(&streamA,fluor_Fitting_fields,&before));
    assert(pb_encode(&streamB,fluor_Fitting_fields,&after));
    assert(streamA.bytes_written==streamB.bytes_written);
    assert(std::memcmp(bytesA,bytesB,streamA.bytes_written)==0);
  }
}

void testRejectUnknownOnlyScalarCoefficientMessages() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  // Field 63 varint=1 is a syntactically valid unknown proto3 field.
  // Decoding it must not publish all-zero known coefficients as a model.
  const uint8_t unknownOnly[]{0xf8,0x03,0x01};
  for (int id=1;id<=10;++id) {
    const auto algo=static_cast<FittingAlgo>(id);
    McuModelAdapter fresh;
    assert(!fresh.create(algo,unknownOnly,sizeof(unknownOnly)));
    assert(std::isnan(fresh.forward(50.)));

    McuModelAdapter current;
    assert(current.createFromProto(goldenFixture(id)));
    const double accepted=current.forward(50.);
    fluor_Fitting before{},after{};
    assert(current.toProto(before));
    assert(!current.create(algo,unknownOnly,sizeof(unknownOnly)));
    assert(current.algo()==algo);
    assert(current.forward(50.)==accepted);
    assert(current.toProto(after));
    assert(after.method==before.method);
    assert(after.which_params==before.which_params);
    assert(after.lineMin==before.lineMin);
    assert(after.lineMax==before.lineMax);
  }
  // A recognized scalar payload still decodes normally.
  const auto known=goldenFixture(int(FittingAlgo::Linear));
  uint8_t bytes[64]{};
  auto stream=pb_ostream_from_buffer(bytes,sizeof(bytes));
  assert(pb_encode(&stream,fluor_ParamsLinear_fields,&known.params.linear));
  assert(stream.bytes_written>0);
  McuModelAdapter restored;
  assert(restored.create(FittingAlgo::Linear,bytes,stream.bytes_written));
  assert(restored.forward(50.)==103.);
  // Known fields mixed with an unknown future tag must still decode.
  assert(stream.bytes_written+sizeof(unknownOnly)<=sizeof(bytes));
  std::memcpy(bytes+stream.bytes_written,unknownOnly,sizeof(unknownOnly));
  McuModelAdapter compatible;
  assert(compatible.create(FittingAlgo::Linear,bytes,
      stream.bytes_written+sizeof(unknownOnly)));
  assert(compatible.forward(50.)==103.);
}

void testRejectEmptyPiecewiseByteMessages() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  // Syntactically valid protobuf unknown field, no actual segments.
  const uint8_t unknownField[]{0xf8,0x03,0x01};
  // Poly's degree=2 (field 2), but still no polynomial segments.
  const uint8_t noPolySegments[]{0x10,0x02};
  for (auto algo : {FittingAlgo::SplineCubic,FittingAlgo::MultiLine,
                    FittingAlgo::Poly}) {
    const bool poly=algo==FittingAlgo::Poly;
    const uint8_t *src=poly ? noPolySegments : unknownField;
    const size_t len=poly ? sizeof(noPolySegments) : sizeof(unknownField);
    McuModelAdapter model;
    assert(!model.create(algo,src,len));
    assert(std::isnan(model.forward(10.)));
    fluor_Fitting serialized{};
    assert(!model.toProto(serialized));
  }
}

void testMcuDirectDeserializeInvalidatesStaleSamples() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  McuModelAdapter model;
  const std::array<double,4> x{{10.,20.,30.,40.}};
  const std::array<double,4> y{{23.,43.,63.,83.}};
  assert(model.fit(FittingAlgo::Linear,
      reinterpret_cast<const uint8_t*>(x.data()),
      reinterpret_cast<const uint8_t*>(y.data()),x.size()));
  const double previousR=model.calculate_deviation_r();
  assert(std::isfinite(previousR) && previousR>0.99999);
  const double previousForward=model.forward(25.);
  assert(previousForward==53.);

  // A failed coefficient update must preserve the prior model and points.
  const uint8_t invalid[]{0xff,0xff};
  assert(!model.deserialize(invalid,sizeof(invalid)));
  assert(model.forward(25.)==previousForward);
  assert(model.calculate_deviation_r()==previousR);

  // A successful direct deserialize carries coefficients, not the samples
  // that originally calibrated them. The old deviation R must disappear.
  fluor_ParamsLinear changed{};
  changed.k=3.f;
  changed.b=7.f;
  uint8_t bytes[64]{};
  auto stream=pb_ostream_from_buffer(bytes,sizeof(bytes));
  assert(pb_encode(&stream,fluor_ParamsLinear_fields,&changed));
  assert(stream.bytes_written>0);
  assert(model.deserialize(bytes,stream.bytes_written));
  assert(model.algo()==FittingAlgo::Linear);
  assert(model.forward(25.)==82.);
  assert(std::isnan(model.calculate_deviation_r()));

  // New samples may be explicitly associated and evaluated again.
  model.setPoint(reinterpret_cast<const uint8_t*>(x.data()),
                 reinterpret_cast<const uint8_t*>(y.data()),x.size());
  assert(std::isfinite(model.calculate_deviation_r()));
}

void testRawCreateFailurePreservesCalibration() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  // Raw coefficient messages use the same single-slot storage as full
  // fluor_Fitting loads. Corrupt data must not erase the old calibration.
  const uint8_t malformed[]{0xff,0xff};
  for (int id=1;id<=13;++id) {
    McuModelAdapter model;
    assert(model.createFromProto(goldenFixture(id)));
    const double accepted=model.forward(50.);
    assert(std::isfinite(accepted));
    fluor_Fitting prior{}, after{};
    assert(model.toProto(prior));
    assert(!model.create(FittingAlgo::Linear,malformed,sizeof(malformed)));
    assert(model.algo()==static_cast<FittingAlgo>(id));
    assert(model.forward(50.)==accepted);
    assert(model.toProto(after));
    uint8_t a[1024]{},b[1024]{};
    auto streamA=pb_ostream_from_buffer(a,sizeof(a));
    auto streamB=pb_ostream_from_buffer(b,sizeof(b));
    assert(pb_encode(&streamA,fluor_Fitting_fields,&prior));
    assert(pb_encode(&streamB,fluor_Fitting_fields,&after));
    assert(streamA.bytes_written==streamB.bytes_written);
    assert(std::memcmp(a,b,streamA.bytes_written)==0);
  }

  McuModelAdapter model;
  assert(model.createFromProto(goldenFixture(int(FittingAlgo::Log))));
  auto linear=goldenFixture(int(FittingAlgo::Linear));
  uint8_t bytes[64]{};
  auto stream=pb_ostream_from_buffer(bytes,sizeof(bytes));
  assert(pb_encode(&stream,fluor_ParamsLinear_fields,&linear.params.linear));
  assert(model.create(FittingAlgo::Linear,bytes,stream.bytes_written));
  assert(model.algo()==FittingAlgo::Linear);
  assert(model.forward(50.)==103.);
}

void testSetPointRejectsInvalidExternalViews() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  McuModelAdapter model;
  assert(model.createFromProto(goldenFixture(int(FittingAlgo::Linear))));
  const std::array<double,4> x{{10.,20.,30.,40.}};
  const std::array<double,4> y{{23.,43.,63.,83.}};
  const auto* xs=reinterpret_cast<const uint8_t*>(x.data());
  const auto* ys=reinterpret_cast<const uint8_t*>(y.data());
  model.setPoint(xs,ys,x.size());
  const double acceptedR=model.calculate_deviation_r();
  assert(std::isfinite(acceptedR));
  assert(acceptedR>0.99999);

  // A bad view must not replace a working set of calibration samples:
  // never dereference these invalid views, even for SIZE_MAX.
  model.setPoint(nullptr,ys,x.size());
  assert(model.calculate_deviation_r()==acceptedR);
  model.setPoint(xs,nullptr,x.size());
  assert(model.calculate_deviation_r()==acceptedR);
  model.setPoint(xs,ys,0);
  assert(model.calculate_deviation_r()==acceptedR);
  model.setPoint(xs,ys,1);
  assert(model.calculate_deviation_r()==acceptedR);
  model.setPoint(xs,ys,calibfit::Limits::max_points+1);
  assert(model.calculate_deviation_r()==acceptedR);
  model.setPoint(xs,ys,std::numeric_limits<std::size_t>::max());
  assert(model.calculate_deviation_r()==acceptedR);
  model.setPoint(xs+1,ys,x.size());
  assert(model.calculate_deviation_r()==acceptedR);
  model.setPoint(xs,ys+1,x.size());
  assert(model.calculate_deviation_r()==acceptedR);

  // An accepted replacement view remains usable.
  const std::array<double,3> otherX{{10.,20.,30.}};
  const std::array<double,3> otherY{{25.,45.,65.}};
  model.setPoint(reinterpret_cast<const uint8_t*>(otherX.data()),
                 reinterpret_cast<const uint8_t*>(otherY.data()),
                 otherX.size());
  const double updatedR=model.calculate_deviation_r();
  assert(std::isfinite(updatedR) && updatedR>0.99 && updatedR<0.999);
}

void testFitResultCodecRejectsFloatCollapsedDomains() {
  using calibfit::FittingAlgo;
  using calibfit::core::Domain;
  using calibfit::core::FitResult;
  calibfit::core::Parameters params{};
  params.scalar_count=2;
  params.scalars[0]=2.f;
  params.scalars[1]=3.f;
  FitResult snapshot;
  fluor_Fitting encoded{};
  assert(FitResult::from_parameters(FittingAlgo::Linear,Domain{10.,30.},
                                    params,snapshot));
  assert(calibfit::codec::encode_fit_result(snapshot,encoded));
  assert(encoded.lineMin==10.f && encoded.lineMax==30.f);
  for (const auto& range : {Domain{16777216.,16777217.},
                            Domain{1e-50,2e-50},
                            Domain{0.,std::numeric_limits<double>::max()}}) {
    assert(FitResult::from_parameters(FittingAlgo::Linear,range,
                                     params,snapshot));
    assert(!calibfit::codec::encode_fit_result(snapshot,encoded));
    assert(encoded.lineMin==10.f && encoded.lineMax==30.f);
    assert(encoded.which_params==fluor_Fitting_linear_tag);
    assert(encoded.params.linear.k==2.f);
    assert(encoded.params.linear.b==3.f);
  }
  assert(FitResult::from_parameters(FittingAlgo::Linear,Domain{10.,10.},
                                    params,snapshot));
  assert(calibfit::codec::encode_fit_result(snapshot,encoded));
  assert(encoded.lineMin==10.f && encoded.lineMax==10.f);
}

void testInvalidDomainDoesNotCorruptCalibration() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  McuModelAdapter model;
  const double nan=std::numeric_limits<double>::quiet_NaN();
  const double inf=std::numeric_limits<double>::infinity();
  model.setDomain(nan,100.);
  model.setDomain(100.,0.);
  model.setDomain(0.,std::numeric_limits<double>::max());
  model.setDomain(16777216.,16777217.);
  model.setDomain(1e-50,2e-50);
  const std::array<double,3> x{{10.,20.,30.}}, y{{23.,43.,63.}};
  assert(model.fit(FittingAlgo::Linear,
      reinterpret_cast<const uint8_t*>(x.data()),
      reinterpret_cast<const uint8_t*>(y.data()),x.size()));
  double low=0.,high=0.;
  model.getDomain(low,high);
  assert(low==10. && high==30.);
  const double result=model.inverse(53.);
  assert(result==25.);
  fluor_Fitting before{};
  assert(model.toProto(before));
  for (const auto& bounds : {std::array<double,2>{nan,30.},
                            std::array<double,2>{10.,inf},
                            std::array<double,2>{-inf,30.},
                            std::array<double,2>{31.,30.},
                            std::array<double,2>{0.,std::numeric_limits<double>::max()},
                            std::array<double,2>{-std::numeric_limits<double>::max(),30.},
                            std::array<double,2>{16777216.,16777217.},
                            std::array<double,2>{1e-50,2e-50}}) {
    model.setDomain(bounds[0],bounds[1]);
    model.getDomain(low,high);
    assert(low==10. && high==30.);
    assert(model.inverse(53.)==result);
    fluor_Fitting after{};
    assert(model.toProto(after));
    assert(after.lineMin==before.lineMin);
    assert(after.lineMax==before.lineMax);
  }
  const std::array<double,3> hugeX{{1.e40,2.e40,3.e40}};
  assert(!model.fit(FittingAlgo::Linear,
      reinterpret_cast<const uint8_t*>(hugeX.data()),
      reinterpret_cast<const uint8_t*>(y.data()),hugeX.size()));
  model.getDomain(low,high);
  assert(low==10. && high==30.);
  assert(model.inverse(53.)==result);
}

void testFreshFitDomain() {
  using calibfit::FittingAlgo;
  using calibfit::McuModelAdapter;
  // A configured but unfitted MCU model must not expose zero-filled
  // coefficient defaults as an apparently valid concentration.
  McuModelAdapter unfitted;
  assert(unfitted.create(FittingAlgo::Linear,nullptr,0));
  // Protobuf3 accepts an empty parameter submessage syntactically; this
  // API must not publish its default zero coefficients as a fit.
  std::uint8_t nonnullEmpty[1]{};
  assert(!unfitted.deserialize(nullptr,0));
  assert(!unfitted.deserialize(nonnullEmpty,0));
  assert(std::isnan(unfitted.forward(10.)));
  assert(std::isnan(unfitted.inverse(10.)));
  fluor_Fitting noCalibration{};
  assert(!unfitted.toProto(noCalibration));
  const std::array<double,3> failX{{1.,2.,3.}};
  const std::array<double,3> failY{{4.,4.,4.}};
  assert(!unfitted.fit(FittingAlgo::Linear,
      reinterpret_cast<const uint8_t*>(failX.data()),
      reinterpret_cast<const uint8_t*>(failY.data()),failX.size()));
  assert(std::isnan(unfitted.forward(10.)));
  assert(!unfitted.toProto(noCalibration));
  const std::array<double,6> x{{0.,10.,25.,50.,100.,200.}};
  const std::array<double,6> y{{3.,23.,53.,103.,203.,403.}};
  const auto* xb=reinterpret_cast<const uint8_t*>(x.data());
  const auto* yb=reinterpret_cast<const uint8_t*>(y.data());

  // A fresh MCU adapter must infer the working concentration range from
  // the current calibrators, just like PcModelAdapter::fit.
  McuModelAdapter fresh;
  assert(fresh.fit(FittingAlgo::Linear,xb,yb,x.size()));
  double lo=-1., hi=-1.;
  fresh.getDomain(lo,hi);
  assert(lo==0. && hi==200.);
  assert(std::abs(fresh.inverse(153.)-75.)<1e-4);
  assert(fresh.inverse(-100.)==0.);
  assert(fresh.inverse(10000.)==200.);
  fluor_Fitting wire{};
  assert(fresh.toProto(wire));
  assert(wire.lineMin==0.f && wire.lineMax==200.f);

  // A subsequent successful fit without an explicit domain should adopt
  // the new sample bounds, not keep the previous fit's bounds.
  const std::array<double,4> nextX{{20.,40.,60.,80.}};
  const std::array<double,4> nextY{{43.,83.,123.,163.}};
  assert(fresh.fit(FittingAlgo::Linear,
      reinterpret_cast<const uint8_t*>(nextX.data()),
      reinterpret_cast<const uint8_t*>(nextY.data()),nextX.size()));
  fresh.getDomain(lo,hi);
  assert(lo==20. && hi==80.);
  assert(fresh.inverse(-100.)==20.);
  assert(fresh.inverse(10000.)==80.);
  assert(fresh.toProto(wire));
  assert(wire.lineMin==20.f && wire.lineMax==80.f);

  // A numerical failure must retain BOTH the old fitted coefficients
  // and the domain obtained from the last successful fit.
  const std::array<double,4> flat{{5.,5.,5.,5.}};
  assert(!fresh.fit(FittingAlgo::Linear,
      reinterpret_cast<const uint8_t*>(nextX.data()),
      reinterpret_cast<const uint8_t*>(flat.data()),nextX.size()));
  fresh.getDomain(lo,hi);
  assert(lo==20. && hi==80.);
  assert(std::abs(fresh.inverse(123.)-60.)<1e-4);
  assert(fresh.toProto(wire));
  assert(wire.lineMin==20.f && wire.lineMax==80.f);

  // An explicitly selected range must not be replaced by sample bounds.
  McuModelAdapter explicitDomain;
  explicitDomain.setDomain(30.,70.);
  assert(explicitDomain.fit(FittingAlgo::Linear,xb,yb,x.size()));
  explicitDomain.getDomain(lo,hi);
  assert(lo==30. && hi==70.);
  assert(explicitDomain.inverse(23.)==30.);
  assert(explicitDomain.inverse(203.)==70.);
  assert(explicitDomain.toProto(wire));
  assert(wire.lineMin==30.f && wire.lineMax==70.f);
}

} // namespace

int main() {
  testFitResultCodecRejectsFloatCollapsedDomains();
  testMcuDirectDeserializeInvalidatesStaleSamples();
  testLoadedPiecewiseRetainsRefitConfiguration();
  testRejectUnknownOnlyScalarCoefficientMessages();
  testSetPointRejectsInvalidExternalViews();
  testRawCreateFailurePreservesCalibration();
  testInvalidDomainDoesNotCorruptCalibration();
  testRejectEmptyPiecewiseByteMessages();
  testMaximalPiecewiseRollback();
  testFreshFitDomain();
  testAllThirteenModelVectors();
  testRejectCorruptedWireParameters();
  using calibfit::McuModelAdapter;
  using calibfit::FittingAlgo;
  fluor_Fitting fixture{};
  fixture.method=static_cast<int>(FittingAlgo::Linear);
  fixture.which_params=fluor_Fitting_linear_tag;
  fixture.lineMin=0.f;
  fixture.lineMax=200.f;
  fixture.params.linear.k=2.f;
  fixture.params.linear.b=3.f;

  McuModelAdapter m;
  // Reconstruct repeatedly in the same aligned storage; old model must die.
  for (int i=0;i<25;++i) {
    assert(m.createFromProto(fixture));
    assert(std::abs(m.forward(10.)-23.)<1e-8);
    assert(std::abs(m.inverse(23.)-10.)<1e-8);
  }
  fluor_Fitting encoded{};
  assert(m.toProto(encoded));
  assert(encoded.which_params==fluor_Fitting_linear_tag);
  assert(encoded.params.linear.k==2.f);
  assert(encoded.params.linear.b==3.f);

  fluor_Fitting mismatch=fixture;
  mismatch.which_params=fluor_Fitting_log_tag;
  assert(!m.createFromProto(mismatch));
  // Failed protobuf replacement must preserve the last good calibration.
  assert(m.algo()==FittingAlgo::Linear);
  assert(m.forward(10.)==23.);
  fluor_Fitting unchanged{};
  assert(m.toProto(unchanged));
  assert(unchanged.which_params==fluor_Fitting_linear_tag);
  assert(unchanged.params.linear.k==2.f);
  assert(unchanged.params.linear.b==3.f);

  assert(!m.create(FittingAlgo::Linear,nullptr,3));
  assert(m.create(FittingAlgo::Linear,nullptr,0));
  const std::array<double,6> x{{0,10,25,50,100,200}};
  const std::array<double,6> y{{3,23,53,103,203,403}};
  assert(m.fit(FittingAlgo::Linear,
               reinterpret_cast<const uint8_t*>(x.data()),
               reinterpret_cast<const uint8_t*>(y.data()),x.size()));
  assert(std::abs(m.forward(75.)-153.)<1e-4);
  assert(std::abs(m.inverse(153.)-75.)<1e-4);

  // Recalibrating an existing algorithm must be failure-atomic: the
  // low-level model already restores its coefficients on fit failure.
  // The MCU adapter must not erase the last usable calibration.
  fluor_Fitting beforeFailedFit{};
  assert(m.toProto(beforeFailedFit));
  const double beforePrediction=m.forward(75.);
  const double beforeInverse=m.inverse(153.);
  const double beforeDeviation=m.calculate_deviation_r();
  assert(std::isfinite(beforeDeviation));

  auto invalidY=y;
  invalidY[2]=std::numeric_limits<double>::quiet_NaN();
  assert(!m.fit(FittingAlgo::Linear,
                reinterpret_cast<const uint8_t*>(x.data()),
                reinterpret_cast<const uint8_t*>(invalidY.data()),x.size()));
  assert(std::abs(m.forward(75.)-beforePrediction)<1e-8);
  assert(std::abs(m.inverse(153.)-beforeInverse)<1e-8);
  assert(m.calculate_deviation_r()==beforeDeviation);

  // Valid input can still fail the numeric solver. A flat response has
  // no invertible linear slope; it exercises ModelCRTP::fit's rollback,
  // not merely the adapter's sample preflight.
  const std::array<double,6> flatY{{5.,5.,5.,5.,5.,5.}};
  assert(!m.fit(FittingAlgo::Linear,
                reinterpret_cast<const uint8_t*>(x.data()),
                reinterpret_cast<const uint8_t*>(flatY.data()),x.size()));
  assert(std::abs(m.forward(75.)-beforePrediction)<1e-8);
  assert(std::abs(m.inverse(153.)-beforeInverse)<1e-8);
  assert(m.calculate_deviation_r()==beforeDeviation);

  // An invalid request for a *different* algorithm must be rejected
  // before destroying the existing model in the single MCU storage slot.
  assert(!m.fit(FittingAlgo::Log,
                reinterpret_cast<const uint8_t*>(x.data()),
                reinterpret_cast<const uint8_t*>(invalidY.data()),x.size()));
  assert(std::abs(m.forward(75.)-beforePrediction)<1e-8);
  assert(std::abs(m.inverse(153.)-beforeInverse)<1e-8);
  assert(!m.fit(static_cast<FittingAlgo>(999),
                reinterpret_cast<const uint8_t*>(x.data()),
                reinterpret_cast<const uint8_t*>(y.data()),x.size()));
  assert(std::abs(m.forward(75.)-beforePrediction)<1e-8);

  // Valid pointers with too few points reach ModelCRTP::fit and must
  // preserve the same model just like a malformed response.
  assert(!m.fit(FittingAlgo::Linear,
                reinterpret_cast<const uint8_t*>(x.data()),
                reinterpret_cast<const uint8_t*>(y.data()),1));
  assert(std::abs(m.forward(75.)-beforePrediction)<1e-8);
  fluor_Fitting afterFailedFit{};
  assert(m.toProto(afterFailedFit));
  assert(afterFailedFit.method==beforeFailedFit.method);
  assert(afterFailedFit.lineMin==beforeFailedFit.lineMin);
  assert(afterFailedFit.lineMax==beforeFailedFit.lineMax);
  assert(afterFailedFit.which_params==beforeFailedFit.which_params);
  assert(afterFailedFit.params.linear.k==beforeFailedFit.params.linear.k);
  assert(afterFailedFit.params.linear.b==beforeFailedFit.params.linear.b);

  // Valid samples may be unusable for a different algorithm: x=0 is
  // illegal for logarithmic fitting. Switching algorithms must not
  // erase a previously accepted linear calibration.
  assert(!m.fit(FittingAlgo::Log,
      reinterpret_cast<const uint8_t*>(x.data()),
      reinterpret_cast<const uint8_t*>(y.data()),x.size()));
  assert(m.algo()==FittingAlgo::Linear);
  assert(std::abs(m.forward(75.)-beforePrediction)<1e-8);
  assert(std::abs(m.inverse(153.)-beforeInverse)<1e-8);
  assert(m.calculate_deviation_r()==beforeDeviation);
  fluor_Fitting restored{};
  assert(m.toProto(restored));
  assert(restored.method==beforeFailedFit.method);
  assert(restored.which_params==beforeFailedFit.which_params);
  assert(restored.lineMin==beforeFailedFit.lineMin);
  assert(restored.lineMax==beforeFailedFit.lineMax);
  assert(restored.params.linear.k==beforeFailedFit.params.linear.k);
  assert(restored.params.linear.b==beforeFailedFit.params.linear.b);

  // Another algorithm can subsequently replace the restored calibration
  // on a valid fit, without requiring a new McuModelAdapter instance.
  const std::array<double,6> logX{{1.,2.,4.,8.,16.,32.}};
  std::array<double,6> logY{};
  for (std::size_t i=0;i<logX.size();++i)
    logY[i]=1.+2.*std::log(logX[i]);
  assert(m.fit(FittingAlgo::Log,
      reinterpret_cast<const uint8_t*>(logX.data()),
      reinterpret_cast<const uint8_t*>(logY.data()),logX.size()));
  assert(m.algo()==FittingAlgo::Log);
  assert(std::abs(m.inverse(m.forward(8.))-8.)<0.01);
  double logLow=0.,logHigh=0.;
  m.getDomain(logLow,logHigh);
  // This adapter previously loaded an explicitly persisted [0,200]
  // domain. A later algorithm change preserves that selected range.
  assert(logLow==0. && logHigh==200.);
  // Without a previously explicit domain, a fresh Log fit infers
  // the bounds from its own calibrator set instead.
  McuModelAdapter freshLog;
  assert(freshLog.fit(FittingAlgo::Log,
      reinterpret_cast<const uint8_t*>(logX.data()),
      reinterpret_cast<const uint8_t*>(logY.data()),logX.size()));
  freshLog.getDomain(logLow,logHigh);
  assert(logLow==1. && logHigh==32.);

  // A rejected raw coefficient replacement must retain the last
  // successfully fitted Log model, not expose any half-decoded parameters.
  const uint8_t invalid[]{0xff,0xff};
  const double logResponse=m.forward(8.);
  assert(!m.create(FittingAlgo::Linear,invalid,sizeof(invalid)));
  assert(m.algo()==FittingAlgo::Log);
  assert(m.forward(8.)==logResponse);
  return 0;
}
