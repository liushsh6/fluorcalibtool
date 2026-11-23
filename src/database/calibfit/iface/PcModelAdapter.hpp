#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "CalibEngine.hpp"
#include "FittingEnumDef.hpp"

namespace fluor {
class Fitting;
}

namespace calibfit {

// PC side of CalibEngine: owns the calibration samples and adds protobuf
// messages and text. Calibration UI and persistence only use this class.
class PcModelAdapter {
public:
  FittingAlgo algo() const { return m_engine.algo(); }

  void setDomain(double low, double high) { m_engine.setDomain(low, high); }
  void getDomain(double &low, double &high) const;

  double forward(double x) const { return m_engine.forward(x); }
  double inverse(double y) const { return m_engine.inverse(y); }
  bool valid_on_domain(const Domain &domain) const {
    return m_engine.valid_on_domain(domain);
  }
  double calculate_deviation_r() const;
  // Evaluate R on a contiguous subset of the stored samples.
  double calculate_deviation_r(std::size_t first, std::size_t count) const;
  std::string toString() const;

  // Interior breakpoints and degree of the current segmented fit.
  std::vector<double> breakpoints() const;
  unsigned polynomialDegree() const;

  // Fitting keeps a copy of the samples; loading coefficients discards them.
  bool fit(FittingAlgo algo, const std::vector<double> &x,
           const std::vector<double> &y,
           const std::vector<double> &breakpoints = {},
           unsigned polynomialDegree = 2,
           FitDiagnostics *diagnostics = nullptr);
  bool create(FittingAlgo algo, const std::vector<std::uint8_t> &calibPara);
  bool create(FittingAlgo algo, const Coefficients &coefficients);
  const Coefficients &coefficients() const { return m_engine.coefficients(); }
  bool serialize(std::vector<std::uint8_t> &bytes) const;
  void setPoint(const std::vector<double> &x, const std::vector<double> &y);

  bool createFromProto(const fluor::Fitting &message);
  bool toProto(fluor::Fitting &message) const;

private:
  CalibEngine m_engine;
  std::vector<double> m_x, m_y;
};

} // namespace calibfit
