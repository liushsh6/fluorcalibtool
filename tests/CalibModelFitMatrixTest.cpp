#include <QtTest>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include "database/calibfit/iface/ModelAdapters.hpp"
#include "database/calibfit/codec/FitResultCodec.hpp"

// Synthetic reference curves are independent of the implementation under test.
// No fixture invokes model.forward() to generate its fitting observations.
namespace {
using calibfit::FittingAlgo;
using Case = struct { FittingAlgo algo; const char* name; double max_rel_rmse; };
const std::array<Case,13> cases{{
 {FittingAlgo::Linear,"linear",1e-4},
 {FittingAlgo::Log,"log",1e-4},
 {FittingAlgo::Exp,"exp",1e-4},
 {FittingAlgo::Power,"power",1e-4},
 {FittingAlgo::Hill,"hill",0.04},
 {FittingAlgo::Logist3P,"logist3p",0.08},
 {FittingAlgo::Logist4P,"logist4p",0.08},
 {FittingAlgo::Logist5P,"logist5p",0.12},
 {FittingAlgo::Exp5P,"exp5p",0.12},
 {FittingAlgo::MMF,"mmf",0.08},
 {FittingAlgo::SplineCubic,"spline",0.001},
 {FittingAlgo::MultiLine,"multiline",0.001},
 {FittingAlgo::Poly,"poly",0.001}
}};
double expected(FittingAlgo algo,double x) {
  const double L=std::log(x);
  const double power=std::pow(x,1.2);
  switch (algo) {
    case FittingAlgo::Linear: return 4.+1.2*x;
    case FittingAlgo::Log: return 3.+2.*L;
    case FittingAlgo::Exp: return 2.*std::exp(.012*x);
    case FittingAlgo::Power: return 3.*std::pow(x,.6);
    case FittingAlgo::Hill: return 160.*std::pow(x,1.4)/
         (std::pow(20.,1.4)+std::pow(x,1.4));
    case FittingAlgo::Logist3P: return 180./(1.+5.*std::exp(-.045*x));
    case FittingAlgo::Logist4P: return 4.+146./(1.+std::pow(x/20.,1.5));
    case FittingAlgo::Logist5P: return 4.+150./
         (1.+std::exp(-(-2.+L+.01*x)));
    case FittingAlgo::Exp5P: return 2.+1.2*std::exp(.7*L+.02*L*L+.002*L*L*L);
    case FittingAlgo::MMF: return (5.*100.+150.*power)/(100.+power);
    case FittingAlgo::SplineCubic: return 3.+2.*x;
    case FittingAlgo::MultiLine:
      return 4.+x+.5*std::max(0.,x-8.)+.2*std::max(0.,x-32.);
    case FittingAlgo::Poly:
      return 2.+.5*x+.001*x*x+.0004*std::pow(std::max(0.,x-8.),2.)+
            .0002*std::pow(std::max(0.,x-32.),2.);
  }
  return std::numeric_limits<double>::quiet_NaN();
}
}

class CalibModelFitMatrixTest : public QObject {
 Q_OBJECT
private slots:
 void seededAdversarialFits() {
   std::uint32_t state=0x3b4192f1u;
   const auto next=[&state]() -> std::uint32_t {
     state^=state<<13;
     state^=state>>17;
     state^=state<<5;
     return state;
   };
   int accepted=0, rejected=0;
   for (const auto& row:cases) {
     for (int iteration=0;iteration<64;++iteration) {
       const unsigned count=2u+(next()%15u); // includes underdetermined fits
       std::vector<double> x(count),y(count);
       const double step=0.1+double(next()%100u)/40.;
       for (unsigned i=0;i<count;++i) {
         x[i]=(i+1)*step;
         if ((next()%20u)==0 && i>0) x[i]=x[i-1]; // rank/duplicate
         y[i]=2.+.4*x[i]+.01*double(int(next()%61u)-30);
         if ((next()%40u)==0) y[i]=-y[i]; // log-domain rejection
       }
       if ((next()%32u)==0) x[count/2]=std::numeric_limits<double>::infinity();
       if ((next()%32u)==0) y[count/2]=std::numeric_limits<double>::quiet_NaN();
       const bool segmented=(row.algo==FittingAlgo::SplineCubic ||
                             row.algo==FittingAlgo::MultiLine ||
                             row.algo==FittingAlgo::Poly);
       std::vector<double> cuts;
       if (segmented && count>=4) cuts={x[count/2]};
       calibfit::PcModelAdapter m;
       const bool success=m.fit(row.algo,x,y,cuts,2);
       if (!success) {
         ++rejected;
         QVERIFY(std::isnan(m.forward(1.)));
         continue;
       }
       ++accepted;
       std::vector<uint8_t> bytes;
       QVERIFY(m.serialize(bytes));
       QVERIFY(!bytes.empty() && bytes.size()<=calibfit::Limits::max_proto_bytes);
       calibfit::core::FitResult value;
       QVERIFY(m.result(value));
       QVERIFY(value.valid());
       for (unsigned i=0;i<count;++i) {
         const double actual=m.forward(x[i]);
         QVERIFY(std::isfinite(actual));
         const double pure=value.forward(x[i]);
         QVERIFY(std::isfinite(pure));
         QVERIFY(std::abs(actual-pure)<1e-5*std::max(1.,std::abs(actual)));
       }
     }
   }
   QVERIFY(accepted>0);
   QVERIFY(rejected>0);
   qInfo()<<"Seeded adversarial fitting:"<<accepted<<"accepted,"<<rejected
          <<"rejected; 13 algorithms x 64 inputs";
 }

 void syntheticFits_data() {
   QTest::addColumn<int>("algo");
   QTest::addColumn<double>("limit");
   for (const auto& row: cases)
     QTest::newRow(row.name)<<int(row.algo)<<row.max_rel_rmse;
 }
 void syntheticFits() {
   QFETCH(int,algo);
   QFETCH(double,limit);
   const auto type=static_cast<FittingAlgo>(algo);
   const std::vector<double> x{1,2,4,8,16,32,64,128};
   std::vector<double> y;
   for (double xi:x) y.push_back(expected(type,xi));
   calibfit::PcModelAdapter fit;
   fit.setDomain(1,128);
   const bool piecewise=type==FittingAlgo::Poly ||
       type==FittingAlgo::MultiLine || type==FittingAlgo::SplineCubic;
   const std::vector<double> knots=piecewise
       ? std::vector<double>{8.,32.} : std::vector<double>{};
   const bool ok=fit.fit(type,x,y,knots,2);
   if (!ok) {
     qInfo() << "FITTING BASELINE REJECTED" << algo;
     QFAIL("synthetic reference curve was not fitted");
   }
   // The shared inverse interface must reject invalid requested responses
   // even when an individual algorithm's inverse implementation does not.
   for (double invalid : {
       std::numeric_limits<double>::quiet_NaN(),
       std::numeric_limits<double>::infinity(),
       -std::numeric_limits<double>::infinity()}) {
     QVERIFY2(std::isnan(fit.inverse(invalid)),
              "fitted model accepted nonfinite inverse input");
   }
   fluor::Fitting wire;
   QVERIFY(fit.toProto(wire));
   calibfit::core::FitResult independent;
   QVERIFY(calibfit::codec::decode_fit_result(wire,independent));
   calibfit::core::FitResult fromAdapter;
   QVERIFY(fit.result(fromAdapter));
   QVERIFY(fromAdapter.valid());
   QVERIFY(std::abs(fromAdapter.forward(x[3])-fit.forward(x[3]))<
           1e-6*std::max(1.,std::abs(fit.forward(x[3]))));
   QCOMPARE(int(independent.algo()),algo);
   fluor::Fitting encoded;
   QVERIFY(calibfit::codec::encode_fit_result(independent,encoded));
   calibfit::core::FitResult recovered;
   QVERIFY(calibfit::codec::decode_fit_result(encoded,recovered));
   QVERIFY(recovered.valid());
   // Both adapters must retain the established serialized wire format.
   QCOMPARE(QByteArray::fromStdString(wire.SerializeAsString()),
            QByteArray::fromStdString(encoded.SerializeAsString()));
   QVERIFY(independent.valid());
   double mse=0., yScale=0.;
   for (size_t i=0;i<x.size();++i) {
     const double pred=fit.forward(x[i]);
     QVERIFY(std::isfinite(pred));
     const double v=independent.forward(x[i]);
     QVERIFY(std::abs(v-recovered.forward(x[i]))<1e-7*std::max(1.,std::abs(v)));
     QVERIFY(std::isfinite(v));
     QVERIFY2(std::abs(v-pred) < 1e-5*std::max(1.,std::abs(pred)),
              "immutable parameter evaluation differs from legacy model");
     mse+=std::pow(pred-y[i],2.);
     yScale=std::max(yScale,std::abs(y[i]));
   }
   const double relative=std::sqrt(mse/double(x.size()))/std::max(1.,yScale);
   qInfo() << "FITTING BASELINE" << algo << "relative_rmse" << relative
           << "deviationR" << fit.calculate_deviation_r();
   QVERIFY2(relative<limit,qPrintable(QString("relative RMSE %1 >= %2")
        .arg(relative,0,'g',12).arg(limit,0,'g',12)));
 }
};
QTEST_GUILESS_MAIN(CalibModelFitMatrixTest)
#include "CalibModelFitMatrixTest.moc"
