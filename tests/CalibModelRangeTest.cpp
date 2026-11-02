#include <QtTest>

#include <cmath>
#include <limits>

#include "database/calibfit/iface/ModelAdapters.hpp"

namespace {

fluor::Fitting fittingFor(int algo) {
  fluor::Fitting fitting;
  fitting.set_method(algo);
  fitting.set_linemin(10.0f);
  fitting.set_linemax(100.0f);
  switch (static_cast<calibfit::FittingAlgo>(algo)) {
  case calibfit::FittingAlgo::Linear: {
    auto *p = fitting.mutable_linear();
    p->set_k(2.0f);
    p->set_b(3.0f);
    break;
  }
  case calibfit::FittingAlgo::Log:
    fitting.mutable_log()->set_b(1.0f);
    break;
  case calibfit::FittingAlgo::Exp: {
    auto *p = fitting.mutable_exp();
    p->set_a(1.0f);
    p->set_b(1.0f);
    break;
  }
  case calibfit::FittingAlgo::Power: {
    auto *p = fitting.mutable_power();
    p->set_a(1.0f);
    p->set_b(2.0f);
    break;
  }
  case calibfit::FittingAlgo::Hill: {
    auto *p = fitting.mutable_hill();
    p->set_a(100.0f);
    p->set_b(1.0f);
    p->set_c(50.0f);
    break;
  }
  case calibfit::FittingAlgo::Logist3P: {
    auto *p = fitting.mutable_logist3p();
    p->set_a(100.0f);
    p->set_b(1.0f);
    p->set_c(1.0f / 64.0f);
    break;
  }
  case calibfit::FittingAlgo::Logist4P: {
    auto *p = fitting.mutable_logist4p();
    p->set_a(101.0f);
    p->set_b(50.0f); // Scale parameter in the legacy representation.
    p->set_c(1.0f);
    p->set_d(1.0f);
    break;
  }
  case calibfit::FittingAlgo::Logist5P: {
    auto *p = fitting.mutable_logist5p();
    p->set_k(100.0f);
    p->set_b(1.0f);
    p->set_r(1.0f);
    break;
  }
  case calibfit::FittingAlgo::Exp5P: {
    auto *p = fitting.mutable_exp5p();
    p->set_a(1.0f);
    p->set_b(1.0f);
    break;
  }
  case calibfit::FittingAlgo::MMF: {
    auto *p = fitting.mutable_mmf();
    p->set_a(1.0f);
    p->set_b(50.0f);
    p->set_c(101.0f);
    p->set_d(1.0f);
    break;
  }
  case calibfit::FittingAlgo::Poly: {
    auto *params = fitting.mutable_poly();
    params->set_degree(2);
    auto *segment = params->add_segs();
    segment->set_x0(10.0f);
    // (x-10)^2 + 20(x-10) + 100 = x^2.
    // New parameter schema stores coefficients in ascending power order.
    segment->add_coeffs(100.0f);
    segment->add_coeffs(20.0f);
    segment->add_coeffs(1.0f);
    break;
  }
  case calibfit::FittingAlgo::MultiLine:
    for (float x0 : {10.0f, 40.0f, 70.0f}) {
      auto *segment = fitting.mutable_multiline()->add_segs();
      segment->set_x0(x0);
      segment->set_k(1.0f);
    }
    break;
  case calibfit::FittingAlgo::SplineCubic:
    // Local polynomial: y = c + b*(x-x0) = x.
    for (float x0 : {10.0f, 40.0f, 70.0f}) {
      auto *segment = fitting.mutable_spline()->add_segs();
      segment->set_x0(x0);
      segment->set_b(1.0f);
      segment->set_c(x0);
    }
    break;
  }
  return fitting;
}

// Independent mathematical inputs for the fixtures, without calling forward().
double responseFor(int algo, double x) {
  switch (static_cast<calibfit::FittingAlgo>(algo)) {
  case calibfit::FittingAlgo::Linear:
    return 2.0 * x + 3.0;
  case calibfit::FittingAlgo::Log:
    return std::log(x);
  case calibfit::FittingAlgo::Exp:
    return std::exp(x);
  case calibfit::FittingAlgo::Power:
  case calibfit::FittingAlgo::Poly:
    return x * x;
  case calibfit::FittingAlgo::Hill:
    return 100.0 * x / (50.0 + x);
  case calibfit::FittingAlgo::Logist3P:
    return 100.0 / (1.0 + std::exp(-x / 64.0));
  case calibfit::FittingAlgo::Logist4P:
    return 1.0 + 100.0 / (1.0 + x / 50.0);
  case calibfit::FittingAlgo::Logist5P:
    return 1.0 + 100.0 * x / (1.0 + x);
  case calibfit::FittingAlgo::MMF:
    return (50.0 + 101.0 * x) / (50.0 + x);
  case calibfit::FittingAlgo::Exp5P:
  case calibfit::FittingAlgo::MultiLine:
  case calibfit::FittingAlgo::SplineCubic:
    return x;
  }
  return std::numeric_limits<double>::quiet_NaN();
}

} // namespace

class CalibModelRangeTest : public QObject {
  Q_OBJECT

private slots:
  void boundsFiniteConcentrations_data();
  void boundsFiniteConcentrations();
  void preservesNonFiniteResults_data();
  void preservesNonFiniteResults();
  void usesUpdatedDomain();
  void supportsEqualLimits();
  void leavesForwardCalculationUnchanged();
  void enumAndModelFactoryOrder();
  void segmentedRegressionRoundTrip();
  void segmentedRegressionRejectsInvalid();
  void segmentedPolynomialRoundTrip();
  void segmentedSplineRoundTrip();
  void manualSplineRoundTrip();
  void configurablePolynomialDegrees();
  void segmentedModelValidation();
  void twelveSegmentsRoundTrip();
  void stableLinearFitAndSingularity();
  void invalidPointRejection();
  void legacyLmReportsFailureAndConverges();
};

void CalibModelRangeTest::boundsFiniteConcentrations_data() {
  QTest::addColumn<int>("algo");
  QTest::addColumn<double>("response");
  QTest::addColumn<double>("expected");
  const struct {
    const char *name;
    double concentration;
    double expected;
  } cases[] = {{"below", 5.0, 10.0}, {"lower", 10.0, 10.0},
               {"inside", 50.0, 50.0}, {"upper", 100.0, 100.0},
               {"above", 120.0, 100.0}};
  for (int algo = 1; algo <= 13; ++algo) {
    for (const auto &entry : cases) {
      const QByteArray name = QByteArray::number(algo) + "-" + entry.name;
      QTest::newRow(name.constData())
          << algo << responseFor(algo, entry.concentration) << entry.expected;
    }
  }
}

void CalibModelRangeTest::boundsFiniteConcentrations() {
  QFETCH(int, algo);
  QFETCH(double, response);
  QFETCH(double, expected);
  calibfit::PcModelAdapter model;
  QVERIFY(model.createFromProto(fittingFor(algo)));

  const double actual = model.inverse(response);
  QVERIFY(std::isfinite(actual));
  QVERIFY2(actual >= 10.0 && actual <= 100.0,
           qPrintable(QString("Concentration %1 is outside [10,100]")
                          .arg(actual, 0, 'g', 16)));
  // Existing iterative solvers retain their numerical precision.
  QVERIFY2(std::abs(actual - expected) < 1e-3,
           qPrintable(QString("Expected %1, got %2")
                          .arg(expected).arg(actual, 0, 'g', 16)));
}

void CalibModelRangeTest::preservesNonFiniteResults_data() {
  QTest::addColumn<double>("slope");
  QTest::addColumn<double>("response");
  QTest::addColumn<double>("expected");
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const double inf = std::numeric_limits<double>::infinity();
  const double largest = std::numeric_limits<double>::max();
  QTest::newRow("singular") << 0.0 << 50.0 << nan;
  QTest::newRow("nan") << 1.0 << nan << nan;
  // ModelCRTP::inverse deliberately rejects overflow as NaN rather
  // than exposing infinities as a concentration to UI/device clients.
  QTest::newRow("positive-overflow") << 0.5 << largest << nan;
  QTest::newRow("negative-overflow") << 0.5 << -largest << nan;
}

void CalibModelRangeTest::preservesNonFiniteResults() {
  QFETCH(double, slope);
  QFETCH(double, response);
  QFETCH(double, expected);
  auto fitting = fittingFor(1);
  fitting.mutable_linear()->set_k(static_cast<float>(slope));
  calibfit::PcModelAdapter model;
  QVERIFY(model.createFromProto(fitting));
  const double actual = model.inverse(response);
  if (std::isnan(expected))
    QVERIFY(std::isnan(actual));
  else
    QCOMPARE(actual, expected);
}

void CalibModelRangeTest::usesUpdatedDomain() {
  calibfit::PcModelAdapter model;
  QVERIFY(model.createFromProto(fittingFor(1)));
  model.setDomain(-100.0, -10.0);
  QCOMPARE(model.inverse(-237.0), -100.0); // Unbounded x=-120.
  QCOMPARE(model.inverse(-97.0), -50.0);
  QCOMPARE(model.inverse(-7.0), -10.0); // Unbounded x=-5.
}

void CalibModelRangeTest::supportsEqualLimits() {
  calibfit::PcModelAdapter model;
  QVERIFY(model.createFromProto(fittingFor(1)));
  model.setDomain(10.0, 10.0);
  QCOMPARE(model.inverse(13.0), 10.0);
  QCOMPARE(model.inverse(23.0), 10.0);
  QCOMPARE(model.inverse(243.0), 10.0);
}

void CalibModelRangeTest::leavesForwardCalculationUnchanged() {
  calibfit::PcModelAdapter model;
  QVERIFY(model.createFromProto(fittingFor(1)));
  QCOMPARE(model.forward(5.0), 13.0);
  QCOMPARE(model.forward(120.0), 243.0);
}


void CalibModelRangeTest::enumAndModelFactoryOrder() {
  QCOMPARE(int(calibfit::FittingAlgo::SplineCubic), 11);
  QCOMPARE(int(calibfit::FittingAlgo::MultiLine), 12);
  QCOMPARE(int(calibfit::FittingAlgo::Poly), 13);
  for (const auto algo : {calibfit::FittingAlgo::SplineCubic,
                          calibfit::FittingAlgo::MultiLine,
                          calibfit::FittingAlgo::Poly}) {
    std::unique_ptr<calibfit::ICalibModel> model;
    QVERIFY(calibfit::ModelFactory::create_unique(model, algo));
    QVERIFY(model);
    QCOMPARE(model->algo(), algo);
  }
}

void CalibModelRangeTest::segmentedRegressionRoundTrip() {
  calibfit::PcModelAdapter model;
  model.setDomain(0.0, 200.0);
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  const std::vector<double> y{5, 25, 55, 105, 155, 255};
  QVERIFY(model.fit(calibfit::FittingAlgo::MultiLine, x, y, {50.0}));
  QVERIFY(std::abs(model.forward(50.0) - 105.0) < 1e-4);
  QVERIFY(std::abs(model.forward(75.0) - 130.0) < 1e-4);
  QVERIFY(std::abs(model.inverse(130.0) - 75.0) < 1e-4);

  std::vector<uint8_t> bytes;
  QVERIFY(model.serialize(bytes));
  calibfit::PcModelAdapter restored;
  QVERIFY(restored.create(calibfit::FittingAlgo::MultiLine, bytes));
  restored.setDomain(0.0, 200.0);
  QVERIFY(std::abs(restored.forward(75.0) - 130.0) < 1e-4);
  QVERIFY(std::abs(restored.inverse(130.0) - 75.0) < 1e-4);

  fluor::ParamsMultiLine saved;
  QVERIFY(saved.ParseFromArray(bytes.data(), static_cast<int>(bytes.size())));
  QCOMPARE(saved.segs_size(), 2);
  QCOMPARE(saved.segs(1).x0(), 50.0f);
}

void CalibModelRangeTest::segmentedRegressionRejectsInvalid() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  calibfit::PcModelAdapter model;
  model.setDomain(0.0, 200.0);
  QVERIFY(!model.fit(calibfit::FittingAlgo::MultiLine, x,
                     {0, 1, 2, 3, 4, 5}, {0.0}));
  QVERIFY(!model.fit(calibfit::FittingAlgo::MultiLine, x,
                     {0, 1, 2, 3, 4, 5}, {50.0, 25.0}));
  QVERIFY(!model.fit(calibfit::FittingAlgo::MultiLine, x,
                     {0, 1, 2, 3, 4, 5}, {30.0}));
  QVERIFY(!model.fit(calibfit::FittingAlgo::MultiLine, x,
                     {10, 20, 30, 20, 10, 0}, {50.0}));
  std::vector<double> manyX, manyY;
  for (int i = 0; i < 16; ++i) {
    manyX.push_back(i * 10.0);
    manyY.push_back(i <= 7 ? i * 2.0 : 14.0 + (i - 7) * 1.25);
  }
  QVERIFY(model.fit(calibfit::FittingAlgo::MultiLine, manyX, manyY, {70.0}));
  QVERIFY(std::abs(model.inverse(model.forward(110.0)) - 110.0) < 1e-3);
}


void CalibModelRangeTest::segmentedPolynomialRoundTrip() {
  const std::vector<double> x{0,10,25,50,100,200};
  std::vector<double> y;
  for(double xx:x)y.push_back(8.0+1.5*xx+0.01*xx*xx);
  calibfit::PcModelAdapter fit;
  fit.setDomain(0.0,200.0);
  QVERIFY(fit.fit(calibfit::FittingAlgo::Poly,x,y,{50.0}));
  for(double xx:{0.0,10.0,25.0,50.0,75.0,200.0}) {
    const double actual=fit.forward(xx);
    const double expected=8.0+1.5*xx+0.01*xx*xx;
    QVERIFY(std::abs(actual-expected)<0.02);
    QVERIFY(std::abs(fit.inverse(actual)-xx)<0.01);
  }
  std::vector<uint8_t> bytes;
  QVERIFY(fit.serialize(bytes));
  fluor::ParamsPoly params;
  QVERIFY(params.ParseFromArray(bytes.data(),int(bytes.size())));
  QCOMPARE(params.segs_size(),2);
  QCOMPARE(params.segs(1).x0(),50.0f);
  calibfit::PcModelAdapter decoded;
  QVERIFY(decoded.create(calibfit::FittingAlgo::Poly,bytes));
  decoded.setDomain(0.0,200.0);
  QVERIFY(std::abs(decoded.forward(75.0)-fit.forward(75.0))<1e-4);
}

void CalibModelRangeTest::configurablePolynomialDegrees() {
  const std::vector<double> x{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
  for (unsigned degree=2;degree<=5;++degree) {
    for (int segments=1;segments<=2;++segments) {
      std::vector<double> y;
      for (double value:x) {
        const double h=std::max(0.0,value-7.0);
        y.push_back(3+2*value+0.02*value*value+
                    (segments==2 ? 0.0001*std::pow(h,int(degree)) : 0.0));
      }
      calibfit::PcModelAdapter fit;
      fit.setDomain(0,15);
      const std::vector<double> knots=segments==1
                                        ? std::vector<double>{}
                                        : std::vector<double>{7.0};
      QVERIFY2(fit.fit(calibfit::FittingAlgo::Poly,x,y,knots,degree),
               "polynomial order must fit monotonically with/without knots");
      std::vector<uint8_t> bytes;
      QVERIFY(fit.serialize(bytes));
      fluor::ParamsPoly params;
      QVERIFY(params.ParseFromArray(bytes.data(),int(bytes.size())));
      QCOMPARE(params.degree(),degree);
      QCOMPARE(params.segs_size(),segments);
      for (int i=0;i<segments;++i)
        QCOMPARE(params.segs(i).coeffs_size(),int(degree+1));
      calibfit::PcModelAdapter copy;
      QVERIFY(copy.create(calibfit::FittingAlgo::Poly,bytes));
      copy.setDomain(0,15);
      for (const double sample : {1.0,6.0,9.0,14.0}) {
        QVERIFY(std::abs(copy.forward(sample)-fit.forward(sample))<0.02);
        QVERIFY(std::abs(copy.inverse(copy.forward(sample))-sample)<0.02);
      }
    }
  }
  calibfit::PcModelAdapter bad;
  QVERIFY(!bad.fit(calibfit::FittingAlgo::Poly,x,x,{},1));
  QVERIFY(!bad.fit(calibfit::FittingAlgo::Poly,x,x,{},6));
}

void CalibModelRangeTest::segmentedSplineRoundTrip() {
  const std::vector<double> x{0,10,25,50,100,200};
  std::vector<double> y;
  for(double xx:x)y.push_back(7.0+2.0*xx);
  calibfit::PcModelAdapter fit;
  fit.setDomain(0.0,200.0);
  QVERIFY(fit.fit(calibfit::FittingAlgo::SplineCubic,x,y,{25.0,100.0}));
  for(double xx:{0.0,5.0,25.0,75.0,150.0,200.0}) {
    QVERIFY(std::abs(fit.forward(xx)-(7.0+2*xx))<1e-3);
    QVERIFY(std::abs(fit.inverse(fit.forward(xx))-xx)<1e-3);
  }
  std::vector<uint8_t> bytes;
  QVERIFY(fit.serialize(bytes));
  fluor::ParamsSplineCubic params;
  QVERIFY(params.ParseFromArray(bytes.data(),int(bytes.size())));
  QCOMPARE(params.segs_size(),3);
  QCOMPARE(params.segs(1).x0(),25.0f);
  QCOMPARE(params.segs(2).x0(),100.0f);
  calibfit::PcModelAdapter decoded;
  QVERIFY(decoded.create(calibfit::FittingAlgo::SplineCubic,bytes));
  decoded.setDomain(0.0,200.0);
  QVERIFY(std::abs(decoded.forward(150)-307.0)<1e-3);
}

void CalibModelRangeTest::manualSplineRoundTrip() {
  const std::vector<double> x{0,10,25,50,100,200};
  std::vector<double> y;
  for (double value:x) y.push_back(7.0+2.0*value);
  for (const std::vector<double> cuts :
       {std::vector<double>{25.0},std::vector<double>{25.0,100.0}}) {
    calibfit::PcModelAdapter fit;
    fit.setDomain(0.0,200.0);
    QVERIFY(fit.fit(calibfit::FittingAlgo::SplineCubic,x,y,cuts));
    for (double value : {0.0,15.0,75.0,150.0,200.0}) {
      QVERIFY(std::abs(fit.forward(value)-(7.0+2*value))<1e-3);
      QVERIFY(std::abs(fit.inverse(fit.forward(value))-value)<1e-3);
    }
    std::vector<uint8_t> bytes;
    QVERIFY(fit.serialize(bytes));
    fluor::ParamsSplineCubic params;
    QVERIFY(params.ParseFromArray(bytes.data(),int(bytes.size())));
    QCOMPARE(params.segs_size(),int(cuts.size()+1));
    for (int i=0;i<int(cuts.size());++i)
      QCOMPARE(params.segs(i+1).x0(),float(cuts[size_t(i)]));
    calibfit::PcModelAdapter decoded;
    QVERIFY(decoded.create(calibfit::FittingAlgo::SplineCubic,bytes));
    decoded.setDomain(0.0,200.0);
    QVERIFY(std::abs(decoded.forward(150.0)-307.0)<1e-3);
  }
}

void CalibModelRangeTest::segmentedModelValidation() {
  const std::vector<double> x{0,10,25,50,100,200};
  const std::vector<double> linear{0,10,25,50,100,200};
  calibfit::PcModelAdapter fit;
  fit.setDomain(0.0,200.0);
  for(auto algo:{calibfit::FittingAlgo::MultiLine,
                 calibfit::FittingAlgo::Poly,
                 calibfit::FittingAlgo::SplineCubic}) {
    QVERIFY(!fit.fit(algo,x,linear,{30.0})); // knot not at calibrator
    QVERIFY(!fit.fit(algo,x,linear,{100.0,25.0})); // unordered
    QVERIFY(!fit.fit(algo,{0,10,10,50,100,200},linear,{50.0}));
    QVERIFY(fit.fit(algo,x,linear,{25.0}));
  }
  QVERIFY(!fit.fit(calibfit::FittingAlgo::Poly,
                   {0,1,2,3,4}, {0,2,4,2,0},{}));
  QVERIFY(!fit.fit(calibfit::FittingAlgo::SplineCubic,x,linear,{}));
  QVERIFY(!fit.fit(calibfit::FittingAlgo::SplineCubic,
                   {0,1,2,3,4}, {0,2,4,2,0}, {1.0,3.0}));
}


void CalibModelRangeTest::twelveSegmentsRoundTrip() {
  QCOMPARE(calibfit::Limits::max_multiline_segments, size_t(12));
  QCOMPARE(calibfit::Limits::max_spline_segments, size_t(15));
  std::vector<double> x, y, knots;
  for (int i = 0; i < 16; ++i) {
    x.push_back(double(i * 10));
    y.push_back(double(i * 20 + 5));
    if (i >= 1 && i <= 11) knots.push_back(double(i * 10));
  }
  for (auto algo : {calibfit::FittingAlgo::MultiLine,
                    calibfit::FittingAlgo::Poly,
                    calibfit::FittingAlgo::SplineCubic}) {
    calibfit::PcModelAdapter fit;
    fit.setDomain(0.0, 150.0);
    QVERIFY2(fit.fit(algo,x,y,knots),
             "fit must accept up to 16 calibration points");
    std::vector<uint8_t> packed;
    QVERIFY(fit.serialize(packed));
    QVERIFY(packed.size() <= calibfit::Limits::max_proto_bytes);
    calibfit::PcModelAdapter restored;
    QVERIFY(restored.create(algo, packed));
    restored.setDomain(0.0, 150.0);
    for (double probe : {0.0, 35.0, 90.0, 125.0, 150.0}) {
      QVERIFY(std::abs(restored.forward(probe) - (probe * 2.0 + 5.0)) <
              0.01);
      QVERIFY(std::abs(restored.inverse(restored.forward(probe)) - probe) <
              0.01);
    }
  }
}

void CalibModelRangeTest::stableLinearFitAndSingularity() {
  double coeff[2]{};
  const double x[]{1000000.0,1000001.0,1000002.0,1000003.0};
  const double y[]{2000003.0,2000005.0,2000007.0,2000009.0};
  QVERIFY(linefit(coeff,x,y,4));
  QVERIFY(std::abs(coeff[0]-2.0)<1e-10);
  QVERIFY(std::abs(coeff[1]-3.0)<1e-4);
  const double repeated[]{1.0,1.0,1.0};
  const double responses[]{1.0,2.0,3.0};
  QVERIFY(!linefit(coeff,repeated,responses,3));
  calibfit::PcModelAdapter model;
  QVERIFY(!model.fit(calibfit::FittingAlgo::Linear,
                     {1,1,1},{1,2,3}));
  QVERIFY(!model.fit(calibfit::FittingAlgo::Linear,
                     {0,1,2},{5,5,5}));
}

void CalibModelRangeTest::invalidPointRejection() {
  const double nan=std::numeric_limits<double>::quiet_NaN();
  calibfit::PcModelAdapter fit;
  // A forbidden input must never be silently omitted.
  QVERIFY(!fit.fit(calibfit::FittingAlgo::Exp,
                   {0,1,2,3},{0,2,3,4}));
  QVERIFY(!fit.fit(calibfit::FittingAlgo::Power,
                   {0,1,2,3},{0,2,3,4}));
  QVERIFY(!fit.fit(calibfit::FittingAlgo::Linear,
                   {0,1,2},{1,nan,3}));
  // Four-parameter model cannot be identified from three observations.
  QVERIFY(!fit.fit(calibfit::FittingAlgo::MMF,
                   {1,2,3},{1,2,3}));
  // Zero concentration itself is not globally disallowed.
  QVERIFY(fit.fit(calibfit::FittingAlgo::Linear,
                  {0,1,2},{0,2,4}));
  QVERIFY(std::abs(fit.forward(0))<1e-12);
}

void CalibModelRangeTest::legacyLmReportsFailureAndConverges() {
  auto model=+[](double *p,int n,double x)->double {
    return n==2 ? p[0]+p[1]*x :
           std::numeric_limits<double>::quiet_NaN();
  };
  double xx[]{0,1,2,3,4,5};
  double yy[]{3,5,7,9,11,13};
  double params[]{1,1};
  QVERIFY(nlinfit(model,params,2,xx,yy,6));
  QVERIFY(std::abs(params[0]-3.0)<1e-6);
  QVERIFY(std::abs(params[1]-2.0)<1e-6);
  double yyBad[]{3,5,7,9,11,std::numeric_limits<double>::infinity()};
  QVERIFY(!nlinfit(model,params,2,xx,yyBad,6));
}

QTEST_GUILESS_MAIN(CalibModelRangeTest)
#include "CalibModelRangeTest.moc"
