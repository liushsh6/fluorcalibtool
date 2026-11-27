#include "ModelText.hpp"

#include <cstdarg>
#include <cstddef>
#include <cstdio>

namespace calibfit {

namespace {

void append(std::string &text, const char *format, ...) {
  char line[256];
  va_list arguments;
  va_start(arguments, format);
  const int written = std::vsnprintf(line, sizeof(line), format, arguments);
  va_end(arguments);
  if (written > 0)
    text += line;
}

struct ScalarLayout {
  FittingAlgo algo;
  const char *title;
  const char *names[Limits::max_scalars];
};

const ScalarLayout kScalarLayouts[] = {
    {FittingAlgo::Linear, "Linear", {"k", "b"}},
    {FittingAlgo::Log, "Logarithm", {"a", "b"}},
    {FittingAlgo::Exp, "Exponential", {"a", "b"}},
    {FittingAlgo::Power, "Power", {"a", "b"}},
    {FittingAlgo::Hill, "Hill", {"a", "b", "c"}},
    {FittingAlgo::Logist3P, "Logistic3P", {"a", "b", "c"}},
    {FittingAlgo::Logist4P, "Logistic4P", {"a", "b", "c", "d"}},
    {FittingAlgo::Logist5P, "StandardLogistic5P", {"a", "b", "c", "d", "e"}},
    {FittingAlgo::Exp5P, "Exp5P", {"a", "b", "c", "d", "e"}},
    {FittingAlgo::MMF, "MMF", {"a", "b", "c", "d"}},
};

// Display parameters in ascending powers of (x-x_i). Their stored
// numerical order is unchanged; symbols are presentation-only.
void spline_text(std::string &text, const Coefficients &c) {
  append(text, "Cubic regression spline: %d spans", int(c.segment_count));
  for (int i = 0; i < c.segment_count; ++i) {
    const Segment &s = c.segments[i];
    append(text, "\nseg%d at %.6g: a=%.6g b=%.6g c=%.6g d=%.6g",
           i + 1, double(s.x0), double(s.coeffs[0]), double(s.coeffs[1]),
           double(s.coeffs[2]), double(s.coeffs[3]));
  }
}

void multiline_text(std::string &text, const Coefficients &c, const Domain &d) {
  append(text, "Continuous segmented linear [%.6g, %.6g] (%d pieces)",
         d.low, d.high, int(c.segment_count));
  for (int i = 0; i < c.segment_count; ++i) {
    const Segment &s = c.segments[i];
    append(text, "\nseg%d at %.6g: k=%.6g b=%.6g", i + 1,
           double(s.x0), double(s.coeffs[0]), double(s.coeffs[1]));
  }
}

void poly_text(std::string &text, const Coefficients &c) {
  append(text, "Polynomial degree %d: %d segments", int(c.degree),
         int(c.segment_count));
  static const char *const names[] = {"a", "b", "c", "d", "e", "f"};
  for (int i = 0; i < c.segment_count; ++i) {
    const Segment &s = c.segments[i];
    append(text, "\nseg%d at %.6g:", i + 1, double(s.x0));
    for (int j = 0; j < c.coeff_count && j < 6; ++j)
      append(text, " %s=%.6g", names[j], double(s.coeffs[j]));
  }
}

} // namespace

const char *const *scalar_parameter_names(FittingAlgo algo) {
  for (const auto &layout : kScalarLayouts)
    if (layout.algo == algo)
      return layout.names;
  return nullptr;
}

std::string model_text(FittingAlgo algo, const Coefficients &c,
                       const Domain &domain) {
  std::string text;
  if (algo == FittingAlgo::SplineCubic) {
    spline_text(text, c);
  } else if (algo == FittingAlgo::MultiLine) {
    multiline_text(text, c, domain);
  } else if (algo == FittingAlgo::Poly) {
    poly_text(text, c);
  } else {
    for (const ScalarLayout &layout : kScalarLayouts) {
      if (layout.algo != algo)
        continue;
      append(text, "%s [%.6g ~ %.6g]", layout.title, domain.low, domain.high);
      for (int i = 0; i < c.scalar_count; ++i)
        append(text, "\n%s=%.6g", layout.names[i], double(c.scalars[i]));
    }
  }
  return text;
}

} // namespace calibfit
