#pragma once

#include <cstddef>

#include "../core/Coefficients.hpp"
#include "../core/Domain.hpp"
#include "../core/FitDiagnostics.hpp"
#include "../core/FitOptions.hpp"

namespace calibfit {

// A calibration curve. Models hold no state: the coefficients and the linear
// range are passed in, so one constant object serves every calibration.
class ICalibModel {
public:
  constexpr ICalibModel() {}

  virtual std::size_t min_points(const FitOptions &options) const = 0;

  // Rejects settings the model cannot use, before any sample is looked at.
  virtual bool accepts(const FitOptions &options) const {
    return options.knot_count == 0 && options.degree == 2;
  }

  // Samples are finite and within the point limits. `out` starts zeroed.
  virtual bool fit(const double *x, const double *y, std::size_t n,
                   const FitOptions &options, Coefficients &out) const = 0;

  // Models without detailed solver diagnostics retain a generic failure.
  virtual bool fit_with_diagnostics(const double *x, const double *y,
                                    std::size_t n, const FitOptions &options,
                                    Coefficients &out,
                                    FitDiagnostics &diagnostics) const {
    diagnostics = FitDiagnostics();
    const bool success = fit(x, y, n, options, out);
    diagnostics.status = success ? FitStatus::Success : FitStatus::Failure;
    return success;
  }

  // Failures return NaN.
  virtual double forward(const Coefficients &c, double x) const = 0;
  virtual double inverse(const Coefficients &c, double y,
                         const Domain &domain) const = 0;

  // Whether loaded coefficients describe this model.
  virtual bool valid(const Coefficients &c) const = 0;

  // Whether this curve can be uniquely inverted throughout an ordered range.
  // Structural validity remains separate so an editable draft can still load.
  virtual bool valid_on_domain(const Coefficients &c, const Domain &d) const {
    if (!valid(c) || !d.valid())
      return false;
    const double low = forward(c, d.low), high = forward(c, d.high);
    return std::isfinite(low) && std::isfinite(high) &&
           (d.low == d.high || low != high);
  }

protected:
  ~ICalibModel() = default;
};

} // namespace calibfit
