#include <QtTest>

#include <cmath>
#include <limits>

#include "fitting.pb.h"
#include "database/calibfit/iface/ModelFactory.hpp"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/calibfit/solvers/LevenbergMarquardt.hpp"
#include "database/calibfit/solvers/LineFit.hpp"

namespace {

void addSegment(fluor::Coefficients *coefficients, float x0,
                std::initializer_list<float> values) {
  auto *segment = coefficients->add_segments();
  segment->set_x0(x0);
  for (float value : values)
    segment->add_coeffs(value);
}

fluor::Fitting fittingFor(int algo) {
  fluor::Fitting fitting;
  fitting.set_method(algo);
  fitting.set_linemin(10.0f);
  fitting.set_linemax(100.0f);
  auto *c = fitting.mutable_coefficients();
  const auto scalars = [c](std::initializer_list<float> values) {
    for (float value : values)
      c->add_scalars(value);
  };
  switch (static_cast<calibfit::FittingAlgo>(algo)) {
  case calibfit::FittingAlgo::Linear:
    scalars({2.0f, 3.0f});
    break;
  case calibfit::FittingAlgo::Log:
    scalars({0.0f, 1.0f});
    break;
  case calibfit::FittingAlgo::Exp:
    scalars({1.0f, 1.0f});
    break;
  case calibfit::FittingAlgo::Power:
    scalars({1.0f, 2.0f});
    break;
  case calibfit::FittingAlgo::Hill:
    scalars({100.0f, 1.0f, 50.0f});
    break;
  case calibfit::FittingAlgo::Logist3P:
    scalars({100.0f, 1.0f, 1.0f / 64.0f});
    break;
  case calibfit::FittingAlgo::Logist4P:
    scalars({101.0f, 1.0f, 50.0f, 1.0f});
    break;
  case calibfit::FittingAlgo::Logist5P:
    scalars({101.0f, 1.0f, 50.0f, 1.0f, 2.0f});
    break;
  case calibfit::FittingAlgo::Exp5P:
    scalars({1.0f, 1.0f, 0.0f, 0.0f, 0.0f});
    break;
  case calibfit::FittingAlgo::MMF:
    scalars({1.0f, 50.0f, 101.0f, 1.0f});
    break;
  case calibfit::FittingAlgo::Poly:
    c->set_degree(2);
    // (x-10)^2 + 20(x-10) + 100 = x^2, in ascending powers.
    addSegment(c, 10.0f, {100.0f, 20.0f, 1.0f});
    break;
  case calibfit::FittingAlgo::MultiLine:
    for (float x0 : {10.0f, 40.0f, 70.0f})
      addSegment(c, x0, {1.0f, 0.0f});
    break;
  case calibfit::FittingAlgo::SplineCubic:
    // Local polynomial: y = x0 + (x-x0) = x.
    for (float x0 : {10.0f, 40.0f, 70.0f})
      addSegment(c, x0, {x0, 1.0f, 0.0f, 0.0f});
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
    return 1.0 + 100.0 / std::pow(1.0 + x / 50.0, 2.0);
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
  void everyModelSurvivesSaveAndLoad();
  void savedModelsKeepTheirSegmentation();
  void forwardIgnoresTheLinearRange_data();
  void forwardIgnoresTheLinearRange();
  void deviationIgnoresTheLinearRange();
  void segmentDeviationUsesLocalSamples();
  void coefficientOfDeterminationRetainsNegativeValues();
  void mmfAcceptsABlankCalibrator();
  void mmfInverseFollowsTheResponseDirection();
  void nonPositiveResponsesClampToAnEndpoint();
  void fitWithoutRangeUsesItsSamples();
  void invalidRangeLeavesInverseUnbounded();
  void uncalibratedModelIsUnavailable();
  void loadRejectsInvalidCoefficients();
  void failedFitKeepsTheCalibration();
  void rowOrderDoesNotChangeLogisticFits();
  void logistic4PReportsCoefficientsByFormula();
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
  } cases[] = {{"below", 5.0, 10.0},
               {"lower", 10.0, 10.0},
               {"inside", 50.0, 50.0},
               {"upper", 100.0, 100.0},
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
                          .arg(expected)
                          .arg(actual, 0, 'g', 16)));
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
  QTest::newRow("positive-overflow") << 0.5 << largest << inf;
  QTest::newRow("negative-overflow") << 0.5 << -largest << -inf;
}

void CalibModelRangeTest::preservesNonFiniteResults() {
  QFETCH(double, slope);
  QFETCH(double, response);
  QFETCH(double, expected);
  auto fitting = fittingFor(1);
  fitting.mutable_coefficients()->set_scalars(0, static_cast<float>(slope));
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
  for (const auto algo :
       {calibfit::FittingAlgo::SplineCubic, calibfit::FittingAlgo::MultiLine,
        calibfit::FittingAlgo::Poly}) {
    QVERIFY(calibfit::model_for(algo) != nullptr);
  }
}

void CalibModelRangeTest::everyModelSurvivesSaveAndLoad() {
  const std::vector<double> x{1, 2, 4, 8, 16, 32, 64, 128};
  for (int id = 1; id <= 13; ++id) {
    const auto algo = static_cast<calibfit::FittingAlgo>(id);
    const bool segmented = id >= 11;
    const std::vector<double> knots =
        segmented ? std::vector<double>{8.0} : std::vector<double>{};
    // Segmented fits must stay monotone, which a saturating curve would not.
    std::vector<double> y;
    for (double value : x)
      y.push_back(segmented ? 4.0 + value + 0.5 * std::max(0.0, value - 8.0)
                            : 1.0 + 100.0 * value / (20.0 + value));
    calibfit::PcModelAdapter fitted;
    fitted.setDomain(1.0, 128.0);
    QVERIFY2(fitted.fit(algo, x, y, knots), qPrintable(QString::number(id)));

    std::vector<uint8_t> bytes;
    QVERIFY(fitted.serialize(bytes));
    QVERIFY(bytes.size() <= calibfit::Limits::max_proto_bytes);
    calibfit::PcModelAdapter restored;
    QVERIFY(restored.create(algo, bytes));
    restored.setDomain(1.0, 128.0);
    QCOMPARE(restored.toString(), fitted.toString());
    for (size_t i = 0; i < x.size(); ++i) {
      QCOMPARE(restored.forward(x[i]), fitted.forward(x[i]));
      QCOMPARE(restored.inverse(y[i]), fitted.inverse(y[i]));
    }

    fluor::Fitting message;
    QVERIFY(fitted.toProto(message));
    calibfit::PcModelAdapter fromMessage;
    QVERIFY(fromMessage.createFromProto(message));
    QCOMPARE(fromMessage.forward(10.0), fitted.forward(10.0));
  }
}

void CalibModelRangeTest::savedModelsKeepTheirSegmentation() {
  const std::vector<double> x{1, 2, 4, 8, 16, 32, 64, 128};
  std::vector<double> y;
  for (double value : x)
    y.push_back(3.0 + 2.0 * value + 0.01 * value * value);
  calibfit::PcModelAdapter fitted;
  QVERIFY(fitted.fit(calibfit::FittingAlgo::Poly, x, y, {8.0, 32.0}, 3));
  std::vector<uint8_t> bytes;
  QVERIFY(fitted.serialize(bytes));
  calibfit::PcModelAdapter restored;
  QVERIFY(restored.create(calibfit::FittingAlgo::Poly, bytes));
  QCOMPARE(restored.polynomialDegree(), 3u);
  QCOMPARE(restored.breakpoints(), std::vector<double>({8.0, 32.0}));
}

void CalibModelRangeTest::forwardIgnoresTheLinearRange_data() {
  QTest::addColumn<int>("algo");
  QTest::newRow("logistic3p") << int(calibfit::FittingAlgo::Logist3P);
  QTest::newRow("logistic4p") << int(calibfit::FittingAlgo::Logist4P);
  QTest::newRow("mmf") << int(calibfit::FittingAlgo::MMF);
}

void CalibModelRangeTest::forwardIgnoresTheLinearRange() {
  QFETCH(int, algo);
  calibfit::PcModelAdapter model;
  QVERIFY(model.createFromProto(fittingFor(algo)));
  for (double x : {5.0, 120.0})
    QVERIFY(std::abs(model.forward(x) - responseFor(algo, x)) < 1e-3);
}

void CalibModelRangeTest::deviationIgnoresTheLinearRange() {
  const std::vector<double> x{1, 2, 4, 8, 16, 32, 64, 128};
  std::vector<double> y;
  for (double value : x)
    y.push_back(1.0 + 100.0 / (1.0 + value / 50.0));
  calibfit::PcModelAdapter model;
  model.setDomain(1.0, 128.0);
  QVERIFY(model.fit(calibfit::FittingAlgo::Logist4P, x, y));
  const double covering = model.calculate_deviation_r2();
  model.setDomain(10.0, 20.0);
  QCOMPARE(model.calculate_deviation_r2(), covering);
}

void CalibModelRangeTest::coefficientOfDeterminationRetainsNegativeValues() {
  auto fitting = fittingFor(int(calibfit::FittingAlgo::Linear));
  fitting.mutable_coefficients()->set_scalars(1, 1.0f);
  calibfit::PcModelAdapter model;
  QVERIFY(model.createFromProto(fitting)); // y = 2x + 1
  model.setPoint({1,2,3}, {3,5,7});
  QCOMPARE(model.calculate_deviation_r2(), 1.0);
  model.setPoint({1,2,3}, {3,6,7});
  QVERIFY(std::abs(model.calculate_deviation_r2() - 23.0 / 26.0) < 1e-12);
  model.setPoint({2,2,2}, {3,5,7});
  QCOMPARE(model.calculate_deviation_r2(), 0.0);
  model.setPoint({1,2,3}, {13,15,17});
  QCOMPARE(model.calculate_deviation_r2(), -36.5);
  model.setPoint({1,2,3}, {5,5,5});
  QVERIFY(std::isnan(model.calculate_deviation_r2()));
  model.setPoint({1}, {3});
  QVERIFY(std::isnan(model.calculate_deviation_r2()));
}

void CalibModelRangeTest::segmentDeviationUsesLocalSamples() {
  using A = calibfit::FittingAlgo;
  for (const auto algo : {A::MultiLine, A::SplineCubic}) {
    calibfit::PcModelAdapter model;
    QVERIFY(model.createFromProto(fittingFor(int(algo))));
    // Unsorted input, exact boundary samples, and extrapolation to the left.
    model.setPoint({70,10,40,20,50,80,5}, {70,10,45,20,45,85,5});
    const auto r = model.segmentDeviationR2();
    QCOMPARE(r.size(), std::size_t(3));
    QCOMPARE(r[0], 1.0);
    QVERIFY(std::isnan(r[1]));
    QVERIFY(std::abs(r[2] - (7.0 / 9.0)) < 1e-12);
    model.setPoint({10,40}, {10,40});
    for (double value : model.segmentDeviationR2())
      QVERIFY(std::isnan(value));
  }
  calibfit::PcModelAdapter poly;
  QVERIFY(poly.createFromProto(fittingFor(int(A::Poly))));
  poly.setPoint({10,20,30}, {100,400,901});
  const auto r = poly.segmentDeviationR2();
  QCOMPARE(r.size(), std::size_t(1));
  QCOMPARE(r[0], poly.calculate_deviation_r2());
  calibfit::PcModelAdapter scalar;
  QVERIFY(scalar.createFromProto(fittingFor(int(A::Linear))));
  QVERIFY(scalar.segmentDeviationR2().empty());
}

void CalibModelRangeTest::mmfAcceptsABlankCalibrator() {
  const std::vector<double> x{0, 1, 2, 4, 8, 16, 32, 64};
  std::vector<double> y;
  for (double value : x) {
    const double power = std::pow(value, 1.2);
    y.push_back((500.0 + 150.0 * power) / (100.0 + power));
  }
  calibfit::PcModelAdapter model;
  model.setDomain(0.0, 64.0);
  QVERIFY(model.fit(calibfit::FittingAlgo::MMF, x, y));
  QVERIFY(std::abs(model.forward(0.0) - y.front()) < 1e-3);
  QVERIFY(std::abs(model.inverse(y[4]) - x[4]) < 1e-3);

  auto negative = x;
  negative.front() = -1.0;
  QVERIFY(!model.fit(calibfit::FittingAlgo::MMF, negative, y));
}

void CalibModelRangeTest::mmfInverseFollowsTheResponseDirection() {
  auto fitting = fittingFor(int(calibfit::FittingAlgo::MMF));
  auto *c = fitting.mutable_coefficients();
  c->set_scalars(0, 101.0f); // Falls from a=101 towards c=1.
  c->set_scalars(2, 1.0f);
  calibfit::PcModelAdapter falling;
  QVERIFY(falling.createFromProto(fitting));
  QCOMPARE(falling.inverse(1000.0), 10.0);
  QCOMPARE(falling.inverse(-5.0), 100.0);

  c->set_scalars(2, 101.0f); // No response change, so no unique inverse.
  calibfit::PcModelAdapter flat;
  QVERIFY(flat.createFromProto(fitting));
  QVERIFY(std::isnan(flat.inverse(50.0)));
}

void CalibModelRangeTest::nonPositiveResponsesClampToAnEndpoint() {
  for (const auto algo :
       {calibfit::FittingAlgo::Exp, calibfit::FittingAlgo::Power}) {
    auto fitting = fittingFor(int(algo));
    calibfit::PcModelAdapter rising;
    QVERIFY(rising.createFromProto(fitting));
    QCOMPARE(rising.inverse(0.0), 10.0);
    QCOMPARE(rising.inverse(-1.0), 10.0);

    fitting.mutable_coefficients()->set_scalars(1, -1.0f);
    calibfit::PcModelAdapter falling;
    QVERIFY(falling.createFromProto(fitting));
    QCOMPARE(falling.inverse(0.0), 100.0);
  }
}

void CalibModelRangeTest::fitWithoutRangeUsesItsSamples() {
  calibfit::PcModelAdapter model;
  QVERIFY(model.fit(calibfit::FittingAlgo::Linear, {1, 2, 3, 4}, {3, 5, 7, 9}));
  QCOMPARE(model.inverse(5.0), 2.0);
  QCOMPARE(model.inverse(100.0), 4.0);
  double low = 0.0, high = 0.0;
  model.getDomain(low, high);
  QCOMPARE(low, 1.0);
  QCOMPARE(high, 4.0);
}

void CalibModelRangeTest::invalidRangeLeavesInverseUnbounded() {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  calibfit::PcModelAdapter linear;
  QVERIFY(linear.createFromProto(fittingFor(1)));
  linear.setDomain(100.0, 10.0);
  QCOMPARE(linear.inverse(243.0), 120.0);
  linear.setDomain(nan, nan);
  QCOMPARE(linear.inverse(243.0), 120.0);

  calibfit::PcModelAdapter bisected;
  QVERIFY(bisected.createFromProto(
      fittingFor(int(calibfit::FittingAlgo::Logist4P))));
  bisected.setDomain(100.0, 10.0);
  QVERIFY(std::isnan(bisected.inverse(50.0)));
}

void CalibModelRangeTest::uncalibratedModelIsUnavailable() {
  calibfit::PcModelAdapter model;
  QVERIFY(std::isnan(model.forward(10.0)));
  QVERIFY(std::isnan(model.inverse(10.0)));
  QVERIFY(std::isnan(model.calculate_deviation_r2()));
  QVERIFY(model.toString().empty());
  std::vector<uint8_t> bytes;
  QVERIFY(!model.serialize(bytes));
  fluor::Fitting message;
  QVERIFY(!model.toProto(message));
}

void CalibModelRangeTest::loadRejectsInvalidCoefficients() {
  const auto bytesOf = [](const fluor::Coefficients &c) {
    const std::string text = c.SerializeAsString();
    return std::vector<uint8_t>(text.begin(), text.end());
  };
  calibfit::PcModelAdapter model;
  QVERIFY(model.createFromProto(fittingFor(1)));
  const double before = model.forward(5.0);

  fluor::Coefficients tooMany;
  for (int i = 0; i < 3; ++i)
    tooMany.add_scalars(1.0f);
  fluor::Coefficients notFinite;
  notFinite.add_scalars(std::numeric_limits<float>::quiet_NaN());
  notFinite.add_scalars(1.0f);
  fluor::Coefficients segments;
  addSegment(&segments, 0.0f, {1.0f, 2.0f});
  // The previous format: two fixed32 fields, 1 and 2.
  const std::vector<uint8_t> oldFormat{0x0d, 0, 0, 0x80, 0x3f,
                                       0x15, 0, 0, 0x80, 0x3f};
  for (const auto &bytes :
       {std::vector<uint8_t>{}, std::vector<uint8_t>{0xff, 0xff}, oldFormat,
        bytesOf(tooMany), bytesOf(notFinite), bytesOf(segments)}) {
    QVERIFY(!model.create(calibfit::FittingAlgo::Linear, bytes));
    QCOMPARE(model.forward(5.0), before);
    QCOMPARE(model.algo(), calibfit::FittingAlgo::Linear);
  }

  fluor::Coefficients unordered;
  addSegment(&unordered, 5.0f, {1.0f, 0.0f});
  addSegment(&unordered, 1.0f, {1.0f, 0.0f});
  QVERIFY(!model.create(calibfit::FittingAlgo::MultiLine, bytesOf(unordered)));

  fluor::Coefficients wrongDegree;
  wrongDegree.set_degree(3);
  addSegment(&wrongDegree, 0.0f, {1.0f, 2.0f, 3.0f});
  QVERIFY(!model.create(calibfit::FittingAlgo::Poly, bytesOf(wrongDegree)));
  QCOMPARE(model.forward(5.0), before);
}

void CalibModelRangeTest::failedFitKeepsTheCalibration() {
  calibfit::PcModelAdapter model;
  model.setDomain(0.0, 10.0);
  QVERIFY(model.fit(calibfit::FittingAlgo::Linear, {1, 2, 3}, {3, 5, 7}));
  const double before = model.forward(10.0);
  QVERIFY(!model.fit(calibfit::FittingAlgo::Linear, {1, 1, 1}, {1, 2, 3}));
  QCOMPARE(model.forward(10.0), before);
  // A segmented fit that fails after writing some segments.
  QVERIFY(!model.fit(calibfit::FittingAlgo::MultiLine, {0, 1, 2, 3, 4, 5},
                     {10, 20, 30, 20, 10, 0}, {2.0}));
  QCOMPARE(model.forward(10.0), before);
  QCOMPARE(model.algo(), calibfit::FittingAlgo::Linear);
}

void CalibModelRangeTest::rowOrderDoesNotChangeLogisticFits() {
  std::vector<double> x{1, 2, 4, 8, 16, 32, 64, 128}, y;
  for (double value : x)
    y.push_back(4.0 + 146.0 / (1.0 + std::pow(value / 20.0, 1.5)));
  std::vector<double> reversedX(x.rbegin(), x.rend());
  std::vector<double> reversedY(y.rbegin(), y.rend());
  for (const auto algo :
       {calibfit::FittingAlgo::Logist4P, calibfit::FittingAlgo::Logist5P}) {
    calibfit::PcModelAdapter sorted, reversed;
    QVERIFY(sorted.fit(algo, x, y));
    QVERIFY(reversed.fit(algo, reversedX, reversedY));
    QCOMPARE(reversed.forward(10.0), sorted.forward(10.0));
  }
}

void CalibModelRangeTest::logistic4PReportsCoefficientsByFormula() {
  calibfit::PcModelAdapter model;
  QVERIFY(
      model.createFromProto(fittingFor(int(calibfit::FittingAlgo::Logist4P))));
  QCOMPARE(QString::fromStdString(model.toString()),
           QString("Logistic4P [10 ~ 100]\na=101\nb=1\nc=50\nd=1"));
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

  fluor::Coefficients saved;
  QVERIFY(saved.ParseFromArray(bytes.data(), static_cast<int>(bytes.size())));
  QCOMPARE(saved.segments_size(), 2);
  QCOMPARE(saved.segments(1).x0(), 50.0f);
}

void CalibModelRangeTest::segmentedRegressionRejectsInvalid() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  calibfit::PcModelAdapter model;
  model.setDomain(0.0, 200.0);
  QVERIFY(!model.fit(calibfit::FittingAlgo::MultiLine, x, {0, 1, 2, 3, 4, 5},
                     {0.0}));
  QVERIFY(!model.fit(calibfit::FittingAlgo::MultiLine, x, {0, 1, 2, 3, 4, 5},
                     {50.0, 25.0}));
  QVERIFY(!model.fit(calibfit::FittingAlgo::MultiLine, x, {0, 1, 2, 3, 4, 5},
                     {30.0}));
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
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  std::vector<double> y;
  for (double xx : x)
    y.push_back(8.0 + 1.5 * xx + 0.01 * xx * xx);
  calibfit::PcModelAdapter fit;
  fit.setDomain(0.0, 200.0);
  QVERIFY(fit.fit(calibfit::FittingAlgo::Poly, x, y, {50.0}));
  for (double xx : {0.0, 10.0, 25.0, 50.0, 75.0, 200.0}) {
    const double actual = fit.forward(xx);
    const double expected = 8.0 + 1.5 * xx + 0.01 * xx * xx;
    QVERIFY(std::abs(actual - expected) < 0.02);
    QVERIFY(std::abs(fit.inverse(actual) - xx) < 0.01);
  }
  std::vector<uint8_t> bytes;
  QVERIFY(fit.serialize(bytes));
  fluor::Coefficients params;
  QVERIFY(params.ParseFromArray(bytes.data(), int(bytes.size())));
  QCOMPARE(params.segments_size(), 2);
  QCOMPARE(params.segments(1).x0(), 50.0f);
  calibfit::PcModelAdapter decoded;
  QVERIFY(decoded.create(calibfit::FittingAlgo::Poly, bytes));
  decoded.setDomain(0.0, 200.0);
  QVERIFY(std::abs(decoded.forward(75.0) - fit.forward(75.0)) < 1e-4);
}

void CalibModelRangeTest::configurablePolynomialDegrees() {
  const std::vector<double> x{0, 1, 2,  3,  4,  5,  6,  7,
                              8, 9, 10, 11, 12, 13, 14, 15};
  for (unsigned degree = 2; degree <= 5; ++degree) {
    for (int segments = 1; segments <= 2; ++segments) {
      std::vector<double> y;
      for (double value : x) {
        const double h = std::max(0.0, value - 7.0);
        y.push_back(3 + 2 * value + 0.02 * value * value +
                    (segments == 2 ? 0.0001 * std::pow(h, int(degree)) : 0.0));
      }
      calibfit::PcModelAdapter fit;
      fit.setDomain(0, 15);
      const std::vector<double> knots =
          segments == 1 ? std::vector<double>{} : std::vector<double>{7.0};
      QVERIFY2(fit.fit(calibfit::FittingAlgo::Poly, x, y, knots, degree),
               "polynomial order must fit monotonically with/without knots");
      std::vector<uint8_t> bytes;
      QVERIFY(fit.serialize(bytes));
      fluor::Coefficients params;
      QVERIFY(params.ParseFromArray(bytes.data(), int(bytes.size())));
      QCOMPARE(params.degree(), degree);
      QCOMPARE(params.segments_size(), segments);
      for (int i = 0; i < segments; ++i)
        QCOMPARE(params.segments(i).coeffs_size(), int(degree + 1));
      calibfit::PcModelAdapter copy;
      QVERIFY(copy.create(calibfit::FittingAlgo::Poly, bytes));
      copy.setDomain(0, 15);
      for (const double sample : {1.0, 6.0, 9.0, 14.0}) {
        QVERIFY(std::abs(copy.forward(sample) - fit.forward(sample)) < 0.02);
        QVERIFY(std::abs(copy.inverse(copy.forward(sample)) - sample) < 0.02);
      }
    }
  }
  calibfit::PcModelAdapter bad;
  QVERIFY(!bad.fit(calibfit::FittingAlgo::Poly, x, x, {}, 1));
  QVERIFY(!bad.fit(calibfit::FittingAlgo::Poly, x, x, {}, 6));
}

void CalibModelRangeTest::segmentedSplineRoundTrip() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  std::vector<double> y;
  for (double xx : x)
    y.push_back(7.0 + 2.0 * xx);
  calibfit::PcModelAdapter fit;
  fit.setDomain(0.0, 200.0);
  QVERIFY(fit.fit(calibfit::FittingAlgo::SplineCubic, x, y, {25.0, 100.0}));
  for (double xx : {0.0, 5.0, 25.0, 75.0, 150.0, 200.0}) {
    QVERIFY(std::abs(fit.forward(xx) - (7.0 + 2 * xx)) < 1e-3);
    QVERIFY(std::abs(fit.inverse(fit.forward(xx)) - xx) < 1e-3);
  }
  std::vector<uint8_t> bytes;
  QVERIFY(fit.serialize(bytes));
  fluor::Coefficients params;
  QVERIFY(params.ParseFromArray(bytes.data(), int(bytes.size())));
  QCOMPARE(params.segments_size(), 3);
  QCOMPARE(params.segments(1).x0(), 25.0f);
  QCOMPARE(params.segments(2).x0(), 100.0f);
  calibfit::PcModelAdapter decoded;
  QVERIFY(decoded.create(calibfit::FittingAlgo::SplineCubic, bytes));
  decoded.setDomain(0.0, 200.0);
  QVERIFY(std::abs(decoded.forward(150) - 307.0) < 1e-3);
}

void CalibModelRangeTest::manualSplineRoundTrip() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  std::vector<double> y;
  for (double value : x)
    y.push_back(7.0 + 2.0 * value);
  for (const std::vector<double> cuts :
       {std::vector<double>{25.0}, std::vector<double>{25.0, 100.0}}) {
    calibfit::PcModelAdapter fit;
    fit.setDomain(0.0, 200.0);
    QVERIFY(fit.fit(calibfit::FittingAlgo::SplineCubic, x, y, cuts));
    for (double value : {0.0, 15.0, 75.0, 150.0, 200.0}) {
      QVERIFY(std::abs(fit.forward(value) - (7.0 + 2 * value)) < 1e-3);
      QVERIFY(std::abs(fit.inverse(fit.forward(value)) - value) < 1e-3);
    }
    std::vector<uint8_t> bytes;
    QVERIFY(fit.serialize(bytes));
    fluor::Coefficients params;
    QVERIFY(params.ParseFromArray(bytes.data(), int(bytes.size())));
    QCOMPARE(params.segments_size(), int(cuts.size() + 1));
    for (int i = 0; i < int(cuts.size()); ++i)
      QCOMPARE(params.segments(i + 1).x0(), float(cuts[size_t(i)]));
    calibfit::PcModelAdapter decoded;
    QVERIFY(decoded.create(calibfit::FittingAlgo::SplineCubic, bytes));
    decoded.setDomain(0.0, 200.0);
    QVERIFY(std::abs(decoded.forward(150.0) - 307.0) < 1e-3);
  }
}

void CalibModelRangeTest::segmentedModelValidation() {
  const std::vector<double> x{0, 10, 25, 50, 100, 200};
  const std::vector<double> linear{0, 10, 25, 50, 100, 200};
  calibfit::PcModelAdapter fit;
  fit.setDomain(0.0, 200.0);
  for (auto algo :
       {calibfit::FittingAlgo::MultiLine, calibfit::FittingAlgo::Poly,
        calibfit::FittingAlgo::SplineCubic}) {
    QVERIFY(!fit.fit(algo, x, linear, {30.0}));        // knot not at calibrator
    QVERIFY(!fit.fit(algo, x, linear, {100.0, 25.0})); // unordered
    QVERIFY(!fit.fit(algo, {0, 10, 10, 50, 100, 200}, linear, {50.0}));
    QVERIFY(fit.fit(algo, x, linear, {25.0}));
  }
  QVERIFY(!fit.fit(calibfit::FittingAlgo::Poly, {0, 1, 2, 3, 4},
                   {0, 2, 4, 2, 0}, {}));
  // A cubic regression spline with no interior knots is one complete cubic;
  // an increasing line is a valid member of that family.
  QVERIFY(fit.fit(calibfit::FittingAlgo::SplineCubic, x, linear, {}));
  QVERIFY(std::abs(fit.forward(75.0) - 75.0) < 1e-4);
  QVERIFY(!fit.fit(calibfit::FittingAlgo::SplineCubic, {0, 1, 2, 3, 4},
                   {0, 2, 4, 2, 0}, {1.0, 3.0}));
}

void CalibModelRangeTest::twelveSegmentsRoundTrip() {
  QCOMPARE(calibfit::Limits::max_multiline_segments, size_t(12));
  QCOMPARE(calibfit::Limits::max_spline_segments, size_t(15));
  std::vector<double> x, y, knots;
  for (int i = 0; i < 16; ++i) {
    x.push_back(double(i * 10));
    y.push_back(double(i * 20 + 5));
    if (i >= 1 && i <= 11)
      knots.push_back(double(i * 10));
  }
  for (auto algo :
       {calibfit::FittingAlgo::MultiLine, calibfit::FittingAlgo::Poly}) {
    calibfit::PcModelAdapter fit;
    fit.setDomain(0.0, 150.0);
    QVERIFY2(fit.fit(algo, x, y, knots),
             "fit must accept up to 16 calibration points");
    std::vector<uint8_t> packed;
    QVERIFY(fit.serialize(packed));
    QVERIFY(packed.size() <= calibfit::Limits::max_proto_bytes);
    calibfit::PcModelAdapter restored;
    QVERIFY(restored.create(algo, packed));
    restored.setDomain(0.0, 150.0);
    for (double probe : {0.0, 35.0, 90.0, 125.0, 150.0}) {
      QVERIFY(std::abs(restored.forward(probe) - (probe * 2.0 + 5.0)) < 0.01);
      QVERIFY(std::abs(restored.inverse(restored.forward(probe)) - probe) <
              0.01);
    }
  }

  // Eleven cubic truncated-power knots on this uniform grid form a design
  // with condition number ~9.5e10. The regression rank guard must reject it;
  // wire capacity is a separate contract from numerical fit identifiability.
  calibfit::PcModelAdapter spline;
  spline.setDomain(0.0, 150.0);
  QVERIFY(!spline.fit(calibfit::FittingAlgo::SplineCubic, x, y, knots));
  fluor::Coefficients coefficients;
  for (int i = 0; i < 12; ++i)
    addSegment(&coefficients, float(i * 10), {float(i * 20 + 5), 2, 0, 0});
  const std::string wire = coefficients.SerializeAsString();
  QVERIFY(spline.create(calibfit::FittingAlgo::SplineCubic,
                        std::vector<uint8_t>(wire.begin(), wire.end())));
  std::vector<uint8_t> packed;
  QVERIFY(spline.serialize(packed));
  QVERIFY(packed.size() <= calibfit::Limits::max_proto_bytes);
  calibfit::PcModelAdapter restoredSpline;
  QVERIFY(restoredSpline.create(calibfit::FittingAlgo::SplineCubic, packed));
  restoredSpline.setDomain(0.0, 150.0);
  for (double probe : {0.0, 35.0, 90.0, 125.0, 150.0}) {
    QVERIFY(std::abs(restoredSpline.forward(probe) - (2 * probe + 5)) < .01);
    QVERIFY(std::abs(restoredSpline.inverse(restoredSpline.forward(probe)) -
                     probe) < .01);
  }
}

void CalibModelRangeTest::stableLinearFitAndSingularity() {
  double coeff[2]{};
  const double x[]{1000000.0, 1000001.0, 1000002.0, 1000003.0};
  const double y[]{2000003.0, 2000005.0, 2000007.0, 2000009.0};
  QVERIFY(calibfit::solvers::line_fit(coeff, x, y, 4));
  QVERIFY(std::abs(coeff[0] - 2.0) < 1e-10);
  QVERIFY(std::abs(coeff[1] - 3.0) < 1e-4);
  const double repeated[]{1.0, 1.0, 1.0};
  const double responses[]{1.0, 2.0, 3.0};
  QVERIFY(!calibfit::solvers::line_fit(coeff, repeated, responses, 3));
  calibfit::PcModelAdapter model;
  QVERIFY(!model.fit(calibfit::FittingAlgo::Linear, {1, 1, 1}, {1, 2, 3}));
  QVERIFY(!model.fit(calibfit::FittingAlgo::Linear, {0, 1, 2}, {5, 5, 5}));
}

void CalibModelRangeTest::invalidPointRejection() {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  calibfit::PcModelAdapter fit;
  // A forbidden input must never be silently omitted.
  QVERIFY(!fit.fit(calibfit::FittingAlgo::Exp, {0, 1, 2, 3}, {0, 2, 3, 4}));
  QVERIFY(!fit.fit(calibfit::FittingAlgo::Power, {0, 1, 2, 3}, {0, 2, 3, 4}));
  QVERIFY(!fit.fit(calibfit::FittingAlgo::Linear, {0, 1, 2}, {1, nan, 3}));
  // Four-parameter model cannot be identified from three observations.
  QVERIFY(!fit.fit(calibfit::FittingAlgo::MMF, {1, 2, 3}, {1, 2, 3}));
  // Zero concentration itself is not globally disallowed.
  QVERIFY(fit.fit(calibfit::FittingAlgo::Linear, {0, 1, 2}, {0, 2, 4}));
  QVERIFY(std::abs(fit.forward(0)) < 1e-12);
}

void CalibModelRangeTest::legacyLmReportsFailureAndConverges() {
  auto model = +[](const double *p, int n, double x) -> double {
    return n == 2 ? p[0] + p[1] * x : std::numeric_limits<double>::quiet_NaN();
  };
  double xx[]{0, 1, 2, 3, 4, 5};
  double yy[]{3, 5, 7, 9, 11, 13};
  double params[]{1, 1};
  QVERIFY(calibfit::solvers::levenberg_marquardt(model, params, 2, xx, yy, 6));
  QVERIFY(std::abs(params[0] - 3.0) < 1e-6);
  QVERIFY(std::abs(params[1] - 2.0) < 1e-6);
  double yyBad[]{3, 5, 7, 9, 11, std::numeric_limits<double>::infinity()};
  QVERIFY(
      !calibfit::solvers::levenberg_marquardt(model, params, 2, xx, yyBad, 6));
}

QTEST_GUILESS_MAIN(CalibModelRangeTest)
#include "CalibModelRangeTest.moc"
