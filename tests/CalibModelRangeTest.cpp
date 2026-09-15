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
    auto *p = fitting.mutable_poly();
    p->set_degree(2);
    p->add_a(0.0f);
    p->add_a(0.0f);
    p->add_a(1.0f);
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
    // Parameters produced by fitting y=x: legacy order is cubic, quadratic,
    // linear, constant; the serialized fields are c, b, a, d respectively.
    for (float x0 : {10.0f, 40.0f, 70.0f}) {
      auto *segment = fitting.mutable_spline()->add_segs();
      segment->set_x0(x0);
      segment->set_a(1.0f);
      segment->set_d(x0);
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
  QTest::newRow("positive-overflow") << 0.5 << largest << inf;
  QTest::newRow("negative-overflow") << 0.5 << -largest << -inf;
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

QTEST_GUILESS_MAIN(CalibModelRangeTest)
#include "CalibModelRangeTest.moc"
