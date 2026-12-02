#pragma once

#include <cstddef>
#include <cstdint>

#include "CalibEngine.hpp"
#include "FittingEnumDef.hpp"
#include "fitting.pb.h"

namespace calibfit {

// Firmware side of CalibEngine. Uses no heap and does not copy samples: the
// arrays given to fit() or setPoint() must outlive calculate_deviation_r2().
class McuModelAdapter {
public:
  FittingAlgo algo() const { return m_engine.algo(); }

  void setDomain(double low, double high) { m_engine.setDomain(low, high); }
  void getDomain(double &low, double &high) const;

  double forward(double x) const { return m_engine.forward(x); }
  double inverse(double y, double calibrationFactor = 1.0) const {
    return m_engine.inverse(y, calibrationFactor);
  }
  bool valid_on_domain(const Domain &domain) const {
    return m_engine.valid_on_domain(domain);
  }
  double calculate_deviation_r2() const;

  bool fit(FittingAlgo algo, const double *x, const double *y, std::size_t n,
           const FitOptions &options = FitOptions(),
           FitDiagnostics *diagnostics = nullptr);
  bool create(FittingAlgo algo, const std::uint8_t *bytes, std::size_t size);
  bool serialize(std::uint8_t *buffer, std::size_t capacity,
                 std::size_t *written) const;
  void setPoint(const double *x, const double *y, std::size_t n);

  bool createFromProto(const fluor_Fitting &message);
  bool toProto(fluor_Fitting &message) const;

private:
  CalibEngine m_engine;
  const double *m_x = nullptr;
  const double *m_y = nullptr;
  std::size_t m_n = 0;
};

} // namespace calibfit
