#pragma once

#include <cstddef>
#include <cstdint>

#include "FittingEnumDef.hpp"
#include "ICalibModel.hpp"

namespace calibfit {

// One calibration: the algorithm, its linear range and its coefficients.
// Shared by PcModelAdapter and McuModelAdapter; uses no heap, exceptions or
// RTTI.
//
// New coefficients are built in the unused slot and only replace the current
// ones on success, so a failed fit or load leaves the calibration unchanged.
class CalibEngine {
public:
  bool ready() const { return m_model != nullptr; }
  FittingAlgo algo() const { return m_algo; }

  // Without a configured range, each fit uses the range of its own samples.
  void setDomain(double low, double high) {
    m_domain = Domain(low, high);
    m_domainConfigured = true;
  }
  const Domain &domain() const { return m_domain; }

  bool valid_on_domain(const Domain &domain) const {
    return ready() && m_model->valid_on_domain(coefficients(), domain);
  }

  bool fit(FittingAlgo algo, const double *x, const double *y, std::size_t n,
           const FitOptions &options, FitDiagnostics *diagnostics = nullptr);
  bool load(FittingAlgo algo, const std::uint8_t *bytes, std::size_t size);
  bool load(FittingAlgo algo, const Coefficients &coefficients);
  bool save(std::uint8_t *buffer, std::size_t capacity,
            std::size_t *written) const;

  // NaN until a calibration has been fitted or loaded.
  double forward(double x) const;
  // Apply the positive calibration factor before the final linear-range clamp.
  double inverse(double y, double calibrationFactor = 1.0) const;

  // Coefficient of determination: 1 - SSE/SST, skipping undefined samples.
  // Negative values are valid; fewer than two usable points or zero SST
  // make the statistic undefined.
  bool deviationR2(const double *x, const double *y, std::size_t n,
                  double &result) const;

  const Coefficients &coefficients() const { return m_slots[m_active]; }

private:
  Coefficients &spare() { return m_slots[1 - m_active]; }
  void adopt(const ICalibModel *model, FittingAlgo algo);

  const ICalibModel *m_model = nullptr;
  FittingAlgo m_algo = FittingAlgo::Linear;
  Domain m_domain;
  bool m_domainConfigured = false;
  Coefficients m_slots[2] = {};
  int m_active = 0;
};

} // namespace calibfit
