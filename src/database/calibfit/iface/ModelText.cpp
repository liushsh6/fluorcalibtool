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
    {FittingAlgo::Logist5P, "Logistic5P", {"k", "a", "b", "c", "r"}},
    {FittingAlgo::Exp5P, "Exp5P", {"a", "b", "c", "d", "e"}},
    {FittingAlgo::MMF, "MMF", {"a", "b", "c", "d"}},
};

void spline_text(std::string &text, const Coefficients &c) {
  append(text, "Natural cubic spline: %d spans", int(c.segment_count));
  for (int i = 0; i < c.segment_count; ++i) {
    const Segment &s = c.segments[i];
    append(text, "\nseg%d at %g: c=%g b=%g a=%g d=%g", i + 1, double(s.x0),
           double(s.coeffs[0]), double(s.coeffs[1]), double(s.coeffs[2]),
           double(s.coeffs[3]));
  }
}

void multiline_text(std::string &text, const Coefficients &c, const Domain &d) {
  append(text, "Continuous segmented linear [%g, %g] (%d pieces)", d.low,
         d.high, int(c.segment_count));
  for (int i = 0; i < c.segment_count; ++i) {
    const Segment &s = c.segments[i];
    const double right =
        i + 1 < c.segment_count ? double(c.segments[i + 1].x0) : d.high;
    append(text, "\nseg%d[%g, %g]: k=%g, b=%g", i + 1, double(s.x0), right,
           double(s.coeffs[0]), double(s.coeffs[1]));
  }
}

void poly_text(std::string &text, const Coefficients &c) {
  append(text, "Polynomial degree %d: %d segments", int(c.degree),
         int(c.segment_count));
  for (int i = 0; i < c.segment_count; ++i) {
    const Segment &s = c.segments[i];
    append(text, "\nseg%d at %g: ", i + 1, double(s.x0));
    for (int j = 0; j < c.coeff_count; ++j)
      append(text, "%s%g*dx^%d", j ? " + " : "", double(s.coeffs[j]), j);
  }
}

} // namespace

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
