#include <QtTest>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>
#include "database/calibfit/iface/ModelAdapters.hpp"

using calibfit::FittingAlgo;
using calibfit::PcModelAdapter;

namespace {
constexpr double kTol = 0.02;
const std::vector<double> kX{0., 10., 25., 50., 100., 200.};
std::vector<double> linearResponse(bool descending) {
  std::vector<double> y;
  for (double x : kX) y.push_back(descending ? 405. - 2.*x : 5. + 2.*x);
  return y;
}
const std::array<FittingAlgo, 13> kAll{{
    FittingAlgo::Linear, FittingAlgo::Log, FittingAlgo::Exp,
    FittingAlgo::Power, FittingAlgo::Hill, FittingAlgo::Logist3P,
    FittingAlgo::Logist4P, FittingAlgo::Logist5P, FittingAlgo::Exp5P,
    FittingAlgo::MMF, FittingAlgo::SplineCubic, FittingAlgo::MultiLine,
    FittingAlgo::Poly
}};
}

class CalibModelRobustnessTest final : public QObject {
  Q_OBJECT
private slots:
  void allModelsRejectUnusableSamples();
  void allModelsRejectOverLimitPoints();
  void rejectInvalidModelIdentifiers();
  void rejectMismatchedProtobufOneof();
  void failedCreateDoesNotExposeModel();
  void modelsMustBeFittedBeforeUse();
  void invalidUpdatePreservesLastGoodResult();
  void loadedCoefficientsDiscardStaleSampleMetrics();
  void invalidPcSampleViewsPreserveAcceptedDeviation();
  void descendingPiecewiseRoundTrip();
  void rejectImpossiblePiecewiseInputs();
  void piecewiseCodecRoundTrip();
  void edgeCasesForLinearRegression();
  void mmfInverseClampsBothDirections();
  void inferEffectiveDomainWhenNotExplicit();
  void invalidSetDomainPreservesAcceptedCalibration();
  void resultCodecRejectsFloatCollapsedDomains();
  void rejectCorruptedModelBytes();
  void rejectMalformedCoefficientStructures();
  void rejectEmptyPiecewiseByteMessages();
  void rejectUnknownOnlyScalarCoefficientMessages();
  void rejectNonfiniteScalarProtobufCoefficients();
  void rejectNonfiniteModelDomains();
};

void CalibModelRobustnessTest::allModelsRejectUnusableSamples() {
  const double inf = std::numeric_limits<double>::infinity();
  const double nan = std::numeric_limits<double>::quiet_NaN();
  for (auto algo : kAll) {
    std::unique_ptr<calibfit::ICalibModel> m;
    QVERIFY(calibfit::ModelFactory::create_unique(m, algo));
    const double x[]{0,1,2,3,4,5,6,7};
    const double y[]{1,2,3,4,5,6,7,8};
    const double withNan[]{0,1,2,nan,4,5,6,7};
    const double withInf[]{1,2,3,4,inf,6,7,8};
    QVERIFY(!m->fit(nullptr, y, 8));
    QVERIFY(!m->fit(x, nullptr, 8));
    QVERIFY(!m->fit(x, y, 0));
    QVERIFY(!m->fit(x, y, 1));
    QVERIFY(!m->fit(withNan, y, 8));
    QVERIFY(!m->fit(x, withInf, 8));
  }
}

void CalibModelRobustnessTest::allModelsRejectOverLimitPoints() {
  double x[17]{}, y[17]{};
  for (int i=0;i<17;++i) { x[i]=double(i+1); y[i]=2*x[i]+3; }
  for (auto algo : kAll) {
    std::unique_ptr<calibfit::ICalibModel> m;
    QVERIFY(calibfit::ModelFactory::create_unique(m,algo));
    QVERIFY(!m->fit(x,y,17));
  }
}

void CalibModelRobustnessTest::rejectInvalidModelIdentifiers() {
  std::unique_ptr<calibfit::ICalibModel> m;
  QVERIFY(!calibfit::ModelFactory::create_unique(m,static_cast<FittingAlgo>(0)));
  QVERIFY(!m);
  QVERIFY(!calibfit::ModelFactory::create_unique(m,static_cast<FittingAlgo>(255)));
  QVERIFY(!m);
  QVERIFY(!calibfit::ModelFactory::create_unique(
      m,FittingAlgo::Linear,static_cast<const uint8_t*>(nullptr),5));
  QVERIFY(!m);
}

void CalibModelRobustnessTest::rejectMismatchedProtobufOneof() {
  fluor::Fitting p;
  p.set_method(static_cast<int>(FittingAlgo::Log));
  p.set_linemin(1); p.set_linemax(100);
  p.mutable_linear()->set_k(2);
  p.mutable_linear()->set_b(3);
  PcModelAdapter model;
  QVERIFY2(!model.createFromProto(p), "method and oneof params must agree");
  QVERIFY(std::isnan(model.forward(2.)));
}

void CalibModelRobustnessTest::failedCreateDoesNotExposeModel() {
  PcModelAdapter model;
  QVERIFY(!model.create(FittingAlgo::Linear, {0x80}));
  QVERIFY2(std::isnan(model.forward(10.)), "failed deserialization must leave no active model");
  fluor::Fitting p; p.set_method(static_cast<int>(FittingAlgo::Linear));
  QVERIFY(!model.createFromProto(p)); // missing params
  QVERIFY(std::isnan(model.forward(10.)));
}

void CalibModelRobustnessTest::modelsMustBeFittedBeforeUse() {
  // A constructed model is only configured, not a valid calibration.
  // In particular, zero-initialized linear coefficients are not an
  // acceptable signal response.
  for (auto algo : kAll) {
    std::unique_ptr<calibfit::ICalibModel> model;
    QVERIFY(calibfit::ModelFactory::create_unique(model,algo));
    QVERIFY(model.get()!=nullptr);
    QVERIFY(std::isnan(model->forward(10.)));
    QVERIFY(std::isnan(model->inverse(10.)));
    std::array<uint8_t,128> buffer{};
    std::size_t written=0;
    QVERIFY(!model->serialize(buffer.data(),buffer.size(),&written));
    char display[128]{};
    QVERIFY(!model->to_chars(display,sizeof(display)));
    const double x[]{1.,2.}, y[]{3.,5.};
    double r=0.;
    QVERIFY(!model->calculateDeviationR(x,y,2,r));
  }

  PcModelAdapter pc;
  QVERIFY(pc.create(FittingAlgo::Linear,{}));
  QVERIFY(!pc.deserialize({}));
  QVERIFY(std::isnan(pc.forward(10.)));
  QVERIFY(std::isnan(pc.inverse(10.)));
  fluor::Fitting out;
  QVERIFY(!pc.toProto(out));
}

void CalibModelRobustnessTest::rejectUnknownOnlyScalarCoefficientMessages() {
  // A nonempty proto3 blob containing only an unknown field must not
  // turn default-zero scalar coefficients into a completed calibration.
  const std::vector<uint8_t> unknownOnly{0xf8,0x03,0x01};
  PcModelAdapter current;
  QVERIFY(current.fit(FittingAlgo::Linear,{10.,20.,30.},{23.,43.,63.}));
  const double accepted=current.forward(25.);
  for (int id=1;id<=10;++id) {
    const auto algo=static_cast<FittingAlgo>(id);
    PcModelAdapter fresh;
    QVERIFY2(!fresh.create(algo,unknownOnly),
             "unknown-only protobuf coefficients must be rejected");
    QVERIFY(std::isnan(fresh.forward(25.)));
    QVERIFY(!current.create(algo,unknownOnly));
    QVERIFY(current.algo()==FittingAlgo::Linear);
    QCOMPARE(current.forward(25.),accepted);
  }
  // A real, recognized nonempty coefficient submessage remains loadable.
  std::vector<uint8_t> validBytes;
  QVERIFY(current.serialize(validBytes));
  QVERIFY(!validBytes.empty());
  PcModelAdapter loaded;
  QVERIFY(loaded.create(FittingAlgo::Linear,validBytes));
  QCOMPARE(loaded.forward(25.),accepted);
  // Newer producers may append fields unknown to this firmware. Preserve
  // recognized calibration values instead of rejecting mixed messages.
  auto futureBytes=validBytes;
  futureBytes.insert(futureBytes.end(),unknownOnly.begin(),unknownOnly.end());
  PcModelAdapter compatible;
  QVERIFY(compatible.create(FittingAlgo::Linear,futureBytes));
  QCOMPARE(compatible.forward(25.),accepted);
}

void CalibModelRobustnessTest::rejectEmptyPiecewiseByteMessages() {
  // These syntactically valid proto3 messages have no segments.
  // Field 63 is unknown, and Poly has degree=2 but zero segments.
  const std::vector<uint8_t> unknownField{0xf8,0x03,0x01};
  const std::vector<uint8_t> emptyPoly{0x10,0x02};
  for (auto algo : {FittingAlgo::SplineCubic,FittingAlgo::MultiLine,
                    FittingAlgo::Poly}) {
    PcModelAdapter model;
    const auto& wire=algo==FittingAlgo::Poly ? emptyPoly : unknownField;
    QVERIFY2(!model.create(algo,wire),
             "piecewise model with zero segments was marked as calibrated");
    QVERIFY(std::isnan(model.forward(10.)));
    fluor::Fitting serialized;
    QVERIFY(!model.toProto(serialized));
  }
}

void CalibModelRobustnessTest::invalidPcSampleViewsPreserveAcceptedDeviation() {
  PcModelAdapter model;
  const std::vector<double> x{10.,20.,30.,40.};
  const std::vector<double> y{23.,43.,63.,83.};
  QVERIFY(model.fit(FittingAlgo::Linear,x,y));
  const double original=model.calculate_deviation_r();
  QVERIFY(std::isfinite(original) && original>0.99999);

  const double nan=std::numeric_limits<double>::quiet_NaN();
  model.setPoint(x,{23.,43.,63.}); // unequal lengths
  QCOMPARE(model.calculate_deviation_r(),original);
  model.setPoint({10.},{23.}); // insufficient points
  QCOMPARE(model.calculate_deviation_r(),original);
  model.setPoint({},{});
  QCOMPARE(model.calculate_deviation_r(),original);
  model.setPoint({10.,20.,nan,40.},y);
  QCOMPARE(model.calculate_deviation_r(),original);
  std::vector<double> overX(17),overY(17);
  for (std::size_t i=0;i<overX.size();++i) {
    overX[i]=10.+double(i);
    overY[i]=2.*overX[i]+3.;
  }
  model.setPoint(overX,overY);
  QCOMPARE(model.calculate_deviation_r(),original);

  // A valid replacement changes the metrics, proving the setter did run.
  model.setPoint(x,{25.,45.,65.,85.});
  const double updated=model.calculate_deviation_r();
  QVERIFY(std::isfinite(updated));
  QVERIFY(updated>0.995 && updated<0.997);
}

void CalibModelRobustnessTest::loadedCoefficientsDiscardStaleSampleMetrics() {
  const std::vector<double> x{10.,20.,30.,40.};
  const std::vector<double> y{23.,43.,63.,83.};
  PcModelAdapter oldModel;
  QVERIFY(oldModel.fit(FittingAlgo::Linear,x,y));
  QVERIFY(std::isfinite(oldModel.calculate_deviation_r()));
  fluor::Fitting saved;
  QVERIFY(oldModel.toProto(saved));
  std::vector<uint8_t> raw;
  QVERIFY(oldModel.serialize(raw));
  QVERIFY(!raw.empty());

  // Failed loads must not destroy the accepted curve or its samples.
  QVERIFY(!oldModel.create(FittingAlgo::Linear,{0xff,0xff}));
  QVERIFY(std::isfinite(oldModel.calculate_deviation_r()));
  QCOMPARE(oldModel.forward(25.),53.);
  QVERIFY(!oldModel.deserialize({0xff,0xff}));
  QVERIFY(std::isfinite(oldModel.calculate_deviation_r()));
  QCOMPARE(oldModel.forward(25.),53.);

  // A successful raw parameter replacement has no accompanying samples:
  // the deviation of a previous calibration must not be shown for it.
  QVERIFY(oldModel.create(FittingAlgo::Linear,raw));
  QVERIFY(std::isfinite(oldModel.forward(25.)));
  QVERIFY(std::isnan(oldModel.calculate_deviation_r()));

  // The full protobuf replacement also has no usable sample association.
  QVERIFY(oldModel.fit(FittingAlgo::Linear,x,y));
  QVERIFY(oldModel.createFromProto(saved));
  QVERIFY(std::isnan(oldModel.calculate_deviation_r()));

  // Deserializing a new accepted coefficient payload invalidates prior
  // sample-dependent metrics, even when the algorithm remains Linear.
  QVERIFY(oldModel.fit(FittingAlgo::Linear,x,y));
  QVERIFY(oldModel.deserialize(raw));
  QVERIFY(std::isnan(oldModel.calculate_deviation_r()));

  // Configuring a new empty model does not inherit old sample metrics.
  QVERIFY(oldModel.fit(FittingAlgo::Linear,x,y));
  QVERIFY(oldModel.create(FittingAlgo::Linear,{}));
  QVERIFY(std::isnan(oldModel.forward(25.)));
  QVERIFY(std::isnan(oldModel.calculate_deviation_r()));
}

void CalibModelRobustnessTest::invalidUpdatePreservesLastGoodResult() {
  PcModelAdapter m;
  m.setDomain(0.,200.);
  QVERIFY(m.fit(FittingAlgo::Linear,kX,linearResponse(false)));
  const double before = m.forward(75.);
  QVERIFY(std::isfinite(before));
  auto invalid=linearResponse(false);
  invalid[2]=std::numeric_limits<double>::quiet_NaN();
  QVERIFY(!m.fit(FittingAlgo::Linear,kX,invalid));
  QCOMPARE(m.forward(75.),before);
  std::vector<uint8_t> bytes;
  QVERIFY(m.serialize(bytes));
  QVERIFY(!bytes.empty());
  QVERIFY(!m.deserialize({0x80}));
  QCOMPARE(m.forward(75.),before);
}

void CalibModelRobustnessTest::descendingPiecewiseRoundTrip() {
  for (auto algo : {FittingAlgo::MultiLine,FittingAlgo::Poly,FittingAlgo::SplineCubic}) {
    for (bool descending : {false,true}) {
      PcModelAdapter m;
      m.setDomain(0.,200.);
      const auto y=linearResponse(descending);
      QVERIFY2(m.fit(algo,kX,y,{50.},2), "continuous monotone regression should fit");
      for (double x : {0., 1., 25., 50., 75., 125., 199., 200.}) {
        const double predicted=m.forward(x);
        QVERIFY(std::isfinite(predicted));
        QVERIFY2(std::abs(predicted-(descending?405.-2.*x:5.+2.*x))<kTol,
                 "piecewise forward result differs from exact linear fixture");
        const double back=m.inverse(predicted);
        QVERIFY(std::isfinite(back));
        QVERIFY2(std::abs(back-x)<kTol, "inverse/forward round-trip failed");
      }
      const double low=m.inverse(descending?1000.:-1000.);
      const double high=m.inverse(descending?-1000.:1000.);
      QVERIFY(std::abs(low)<kTol);
      QVERIFY(std::abs(high-200.)<kTol);
    }
  }
}

void CalibModelRobustnessTest::rejectImpossiblePiecewiseInputs() {
  for (auto algo : {FittingAlgo::MultiLine,FittingAlgo::Poly,FittingAlgo::SplineCubic}) {
    const auto y=linearResponse(false);
    PcModelAdapter m; m.setDomain(0,200);
    QVERIFY(!m.fit(algo,kX,y,{-1.}));
    QVERIFY(!m.fit(algo,kX,y,{201.}));
    QVERIFY(!m.fit(algo,kX,y,{25.,25.}));
    QVERIFY(!m.fit(algo,kX,y,{100.,25.}));
    QVERIFY(!m.fit(algo,kX,y,{33.})); // manually selected knots must match a calibrator
    QVERIFY(!m.fit(algo,{0,10,10,50,100,200},y,{50.}));
    // Nonmonotone raw observations can produce a valid monotone LS fit.
  }
}

void CalibModelRobustnessTest::piecewiseCodecRoundTrip() {
  for (auto algo : {FittingAlgo::MultiLine,FittingAlgo::Poly,FittingAlgo::SplineCubic}) {
    PcModelAdapter a; a.setDomain(0,200);
    QVERIFY(a.fit(algo,kX,linearResponse(false),{50.},2));
    std::vector<uint8_t> blob;
    QVERIFY(a.serialize(blob));
    QVERIFY(blob.size()<=calibfit::Limits::max_proto_bytes);
    PcModelAdapter b;
    QVERIFY(b.create(algo,blob));
    b.setDomain(0,200);
    for (double x : {0.,25.,75.,100.,200.}) {
      QVERIFY(std::abs(a.forward(x)-b.forward(x))<kTol);
      QVERIFY(std::abs(b.inverse(b.forward(x))-x)<kTol);
    }
  }
}

void CalibModelRobustnessTest::mmfInverseClampsBothDirections() {
  // The MMF asymptotes are a (x -> 0) and c (x -> infinity).
  // For a descending curve, values below c must clamp to the HIGH
  // concentration boundary, not the low boundary (and vice versa).
  for (bool descending : {false, true}) {
    fluor::Fitting wire;
    wire.set_method(int(FittingAlgo::MMF));
    wire.set_linemin(1.f);
    wire.set_linemax(128.f);
    auto* p=wire.mutable_mmf();
    p->set_a(descending ? 90.f : 10.f);
    p->set_b(20.f);
    p->set_c(descending ? 10.f : 90.f);
    p->set_d(1.f);
    PcModelAdapter model;
    QVERIFY(model.createFromProto(wire));
    const double left=model.forward(1.);
    const double right=model.forward(128.);
    QVERIFY(std::isfinite(left) && std::isfinite(right));
    QVERIFY(descending ? left>right : left<right);
    calibfit::core::FitResult independent;
    QVERIFY(model.result(independent));
    QVERIFY(independent.valid());
    QCOMPARE(model.inverse(-1000.),descending ? 128. : 1.);
    QCOMPARE(model.inverse(1000.),descending ? 1. : 128.);
    QVERIFY(std::isnan(model.inverse(std::numeric_limits<double>::quiet_NaN())));
    QVERIFY(std::isnan(model.inverse(std::numeric_limits<double>::infinity())));
    QVERIFY(std::isnan(model.inverse(-std::numeric_limits<double>::infinity())));
    for (double y : {-1000.,1000.,left,right,(left+right)*0.5}) {
      const double pc=model.inverse(y);
      const double portable=independent.inverse_monotone(y);
      QVERIFY2(std::isfinite(pc) && std::isfinite(portable) &&
               std::abs(pc-portable)<0.02,
               "PC MMF inverse and protocol-free monotone inverse diverged");
    }
    for (double x : {1.,8.,32.,64.,128.}) {
      const double reconstructed=model.inverse(model.forward(x));
      QVERIFY2(std::isfinite(reconstructed) && std::abs(reconstructed-x)<0.02,
               "MMF inverse/forward round-trip must hold in both directions");
    }
  }

  // A constant MMF curve has no unique inverse concentration.
  fluor::Fitting constant;
  constant.set_method(int(FittingAlgo::MMF));
  constant.set_linemin(1.f);
  constant.set_linemax(128.f);
  auto* p=constant.mutable_mmf();
  p->set_a(50.f); p->set_b(20.f); p->set_c(50.f); p->set_d(1.f);
  PcModelAdapter model;
  QVERIFY(model.createFromProto(constant));
  QVERIFY(std::isnan(model.inverse(50.)));
  QVERIFY(std::isnan(model.inverse(40.)));
  QVERIFY(std::isnan(model.inverse(60.)));
}

void CalibModelRobustnessTest::edgeCasesForLinearRegression() {
  PcModelAdapter m;
  m.setDomain(0,200);
  QVERIFY(!m.fit(FittingAlgo::Linear,{1,1,1},{2,3,4}));
  QVERIFY(!m.fit(FittingAlgo::Linear,{0,1,2},{5,5,5}));
  QVERIFY(m.fit(FittingAlgo::Linear,{0,1,2,3},{10,8,6,4}));
  QVERIFY(std::abs(m.inverse(m.forward(1.5))-1.5)<1e-5);
  QVERIFY(std::abs(m.inverse(100.)-0.)<1e-5);
  QVERIFY(std::abs(m.inverse(-1000.)-200.)<1e-5);
}

void CalibModelRobustnessTest::rejectCorruptedModelBytes() {
  for (auto algo : kAll) {
    PcModelAdapter m;
    QVERIFY(!m.create(algo,{0xff,0xff}));
    QVERIFY(std::isnan(m.forward(1.)));
  }
}

void CalibModelRobustnessTest::inferEffectiveDomainWhenNotExplicit() {
  PcModelAdapter model;
  QVERIFY(model.fit(FittingAlgo::Linear,{10,20,30},{23,43,63}));
  double lo=0,hi=0;
  model.getDomain(lo,hi);
  QCOMPARE(lo,10.);
  QCOMPARE(hi,30.);
  QVERIFY(std::abs(model.inverse(model.forward(25.))-25.)<1e-8);
  // An automatically inferred domain must follow new fit input.
  QVERIFY(model.fit(FittingAlgo::Linear,{100,110,120},{203,223,243}));
  model.getDomain(lo,hi);
  QCOMPARE(lo,100.);
  QCOMPARE(hi,120.);
  QVERIFY(std::abs(model.inverse(model.forward(115.))-115.)<1e-8);
  // Explicit UI-selected limits remain authoritative after fitting.
  model.setDomain(105.,115.);
  QVERIFY(model.fit(FittingAlgo::Linear,{100,110,120},{203,223,243}));
  model.getDomain(lo,hi);
  QCOMPARE(lo,105.);
  QCOMPARE(hi,115.);
  QCOMPARE(model.inverse(300.),115.);
}

void CalibModelRobustnessTest::resultCodecRejectsFloatCollapsedDomains() {
  using calibfit::core::Domain;
  using calibfit::core::FitResult;
  calibfit::core::Parameters params{};
  params.scalar_count=2;
  params.scalars[0]=2.f;
  params.scalars[1]=3.f;
  FitResult snapshot;
  fluor::Fitting encoded;

  QVERIFY(FitResult::from_parameters(FittingAlgo::Linear,Domain{10.,30.},
                                     params,snapshot));
  QVERIFY(calibfit::codec::encode_fit_result(snapshot,encoded));
  QCOMPARE(encoded.linemin(),10.f);
  QCOMPARE(encoded.linemax(),30.f);

  for (const auto& range : {Domain{16777216.,16777217.},
                            Domain{1e-50,2e-50},
                            Domain{0.,std::numeric_limits<double>::max()}}) {
    QVERIFY(FitResult::from_parameters(FittingAlgo::Linear,range,
                                       params,snapshot));
    // The failed export must leave the last accepted output unchanged.
    QVERIFY(!calibfit::codec::encode_fit_result(snapshot,encoded));
    QCOMPARE(encoded.method(),int(FittingAlgo::Linear));
    QCOMPARE(encoded.linemin(),10.f);
    QCOMPARE(encoded.linemax(),30.f);
    QVERIFY(encoded.has_linear());
    QCOMPARE(encoded.linear().k(),2.f);
    QCOMPARE(encoded.linear().b(),3.f);
  }
  QVERIFY(FitResult::from_parameters(FittingAlgo::Linear,Domain{10.,10.},
                                     params,snapshot));
  QVERIFY(calibfit::codec::encode_fit_result(snapshot,encoded));
  QCOMPARE(encoded.linemax(),10.f);
}

void CalibModelRobustnessTest::invalidSetDomainPreservesAcceptedCalibration() {
  const double nan=std::numeric_limits<double>::quiet_NaN();
  const double inf=std::numeric_limits<double>::infinity();
  PcModelAdapter model;
  // Rejected initial domain must not make the next fit explicitly bounded.
  for (auto range : {std::array<double,2>{nan,10.},
                     std::array<double,2>{0.,inf},
                     std::array<double,2>{50.,10.},
                     std::array<double,2>{0.,std::numeric_limits<double>::max()},
                     std::array<double,2>{16777216.,16777217.},
                     std::array<double,2>{1e-50,2e-50}}) {
    model.setDomain(range[0],range[1]);
  }
  QVERIFY(model.fit(FittingAlgo::Linear,{10.,20.,30.},{23.,43.,63.}));
  double lo=0.,hi=0.;
  model.getDomain(lo,hi);
  QCOMPARE(lo,10.);
  QCOMPARE(hi,30.);
  const double prediction=model.forward(25.);
  const double inverted=model.inverse(prediction);
  fluor::Fitting prior{};
  QVERIFY(model.toProto(prior));

  for (auto range : {std::array<double,2>{nan,30.},
                     std::array<double,2>{10.,inf},
                     std::array<double,2>{-inf,30.},
                     std::array<double,2>{31.,30.},
                     std::array<double,2>{0.,std::numeric_limits<double>::max()},
                     std::array<double,2>{-std::numeric_limits<double>::max(),30.},
                     std::array<double,2>{16777216.,16777217.},
                     std::array<double,2>{1e-50,2e-50}}) {
    model.setDomain(range[0],range[1]);
    model.getDomain(lo,hi);
    QCOMPARE(lo,10.);
    QCOMPARE(hi,30.);
    QCOMPARE(model.forward(25.),prediction);
    QCOMPARE(model.inverse(prediction),inverted);
    fluor::Fitting after{};
    QVERIFY(model.toProto(after));
    QCOMPARE(after.linemin(),prior.linemin());
    QCOMPARE(after.linemax(),prior.linemax());
  }
  // Finite double inputs still cannot be represented by float wire domains.
  QVERIFY(!model.fit(FittingAlgo::Linear,{1.e40,2.e40,3.e40},{1.,2.,3.}));
  QCOMPARE(model.forward(25.),prediction);
  model.getDomain(lo,hi);
  QCOMPARE(lo,10.);
  QCOMPARE(hi,30.);
}

void CalibModelRobustnessTest::rejectMalformedCoefficientStructures() {
  const auto modelBase=[] {
    fluor::Fitting p;
    p.set_method(int(FittingAlgo::Poly));
    p.set_linemin(0); p.set_linemax(200);
    return p;
  };
  PcModelAdapter model;
  auto data=modelBase();
  auto* poly=data.mutable_poly();
  poly->set_degree(2);
  QVERIFY(!model.createFromProto(data)); // No pieces.
  auto* seg=poly->add_segs();
  seg->set_x0(0);
  seg->add_coeffs(1.f); // Not degree+1 coefficients.
  QVERIFY(!model.createFromProto(data));
  seg->add_coeffs(2.f);
  seg->add_coeffs(3.f);
  QVERIFY(model.createFromProto(data));
  const double valid=model.forward(12.);
  QVERIFY(std::isfinite(valid));
  seg->add_coeffs(4.f); // Too many coefficients.
  QVERIFY(!model.createFromProto(data));
  QCOMPARE(model.forward(12.),valid); // Invalid update is atomic.
  poly->mutable_segs(0)->clear_coeffs();
  for (int i=0;i<3;++i) poly->mutable_segs(0)->add_coeffs(float(i));
  auto* repeated=poly->add_segs();
  repeated->set_x0(0); // Duplicate knots.
  for (int i=0;i<3;++i) repeated->add_coeffs(float(i));
  QVERIFY(!model.createFromProto(data));
  data.set_linemax(std::numeric_limits<float>::infinity());
  QVERIFY(!model.createFromProto(data));
}


void CalibModelRobustnessTest::rejectNonfiniteScalarProtobufCoefficients() {
  const std::array<const char*,10> fieldNames{{
    "linear","log","exp","power","hill","logist3p",
    "logist4p","logist5p","exp5p","mmf"
  }};
  for (int algo=1;algo<=10;++algo) {
    fluor::Fitting original;
    original.set_method(algo);
    original.set_linemin(1.f);
    original.set_linemax(100.f);
    const auto* field=original.GetDescriptor()->FindFieldByName(
        fieldNames[size_t(algo-1)]);
    QVERIFY(field && field->cpp_type()==google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE);
    auto* params=original.GetReflection()->MutableMessage(&original,field);
    const auto* desc=params->GetDescriptor();
    const auto* reflect=params->GetReflection();
    for (int f=0;f<desc->field_count();++f) {
      const auto* coeff=desc->field(f);
      QCOMPARE(int(coeff->cpp_type()),
               int(google::protobuf::FieldDescriptor::CPPTYPE_FLOAT));
      reflect->SetFloat(params,coeff,1.f);
    }
    PcModelAdapter model;
    QVERIFY2(model.createFromProto(original),"valid coefficients must decode");
    const double previous=model.forward(10.);
    QVERIFY(std::isfinite(previous));

    for (int f=0;f<desc->field_count();++f) {
      const auto* coeff=desc->field(f);
      for (float invalid : {
          std::numeric_limits<float>::quiet_NaN(),
          std::numeric_limits<float>::infinity(),
          -std::numeric_limits<float>::infinity()}) {
        auto damaged=original;
        auto* mutableParams=damaged.GetReflection()->MutableMessage(&damaged,field);
        mutableParams->GetReflection()->SetFloat(mutableParams,coeff,invalid);
        QVERIFY2(!model.createFromProto(damaged),
                 "nonfinite scalar coefficient must not be accepted");
        QCOMPARE(model.forward(10.),previous);
      }
    }
  }
}

void CalibModelRobustnessTest::rejectNonfiniteModelDomains() {
  const float nan=std::numeric_limits<float>::quiet_NaN();
  const float inf=std::numeric_limits<float>::infinity();
  for (int method=1;method<=13;++method) {
    fluor::Fitting fitting;
    fitting.set_method(method);
    fitting.set_linemin(1.f);
    fitting.set_linemax(100.f);
    const std::array<const char*,13> tags{{
      "linear","log","exp","power","hill","logist3p",
      "logist4p","logist5p","exp5p","mmf",
      "spline","multiline","poly"
    }};
    const auto* field=fitting.GetDescriptor()->FindFieldByName(
      tags[size_t(method-1)]);
    QVERIFY(field);
    auto* params=fitting.GetReflection()->MutableMessage(&fitting,field);
    if (method<=10) {
      const auto* desc=params->GetDescriptor();
      for (int i=0;i<desc->field_count();++i)
        params->GetReflection()->SetFloat(params,desc->field(i),1.f);
    } else if (method==11) {
      auto* segment=fitting.mutable_spline()->add_segs();
      segment->set_x0(1.f);
      segment->set_b(1.f);
    } else if (method==12) {
      auto* segment=fitting.mutable_multiline()->add_segs();
      segment->set_x0(1.f);
      segment->set_k(1.f);
    } else {
      auto* poly=fitting.mutable_poly();
      poly->set_degree(2);
      auto* segment=poly->add_segs();
      segment->set_x0(1.f);
      segment->add_coeffs(1.f);
      segment->add_coeffs(1.f);
      segment->add_coeffs(0.f);
    }
    PcModelAdapter model;
    QVERIFY2(model.createFromProto(fitting),"valid model domain fixture");
    const double previous=model.forward(10.);
    QVERIFY(std::isfinite(previous));
    for (float bad : {nan,inf,-inf}) {
      auto damaged=fitting;
      damaged.set_linemin(bad);
      QVERIFY(!model.createFromProto(damaged));
      QCOMPARE(model.forward(10.),previous);
      damaged=fitting;
      damaged.set_linemax(bad);
      QVERIFY(!model.createFromProto(damaged));
      QCOMPARE(model.forward(10.),previous);
    }
    auto reversed=fitting;
    reversed.set_linemin(101.f);
    QVERIFY(!model.createFromProto(reversed));
    QCOMPARE(model.forward(10.),previous);
  }
}

QTEST_GUILESS_MAIN(CalibModelRobustnessTest)
#include "CalibModelRobustnessTest.moc"
