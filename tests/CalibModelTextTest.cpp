#include "database/calibfit/iface/ModelText.hpp"

#include <cstdio>
#include <string>

bool contains(const std::string &text, const char *fragment) {
  if (text.find(fragment) != std::string::npos)
    return true;
  std::fprintf(stderr, "Missing '%s' from:\n%s\n", fragment, text.c_str());
  return false;
}

int main() {
  using namespace calibfit;
  Coefficients c = {};
  c.segment_count = 2;
  c.coeff_count = 4;
  c.segments[0].x0 = 0.0f;
  c.segments[1].x0 = 10.0f;
  for (int i = 0; i < 4; ++i) {
    c.segments[0].coeffs[i] = float(i + 1);
    c.segments[1].coeffs[i] = float(i + 5);
  }
  const std::string spline =
      model_text(FittingAlgo::SplineCubic, c, Domain(0.0, 20.0));
  if (!contains(spline, "seg1 at 0: a=1 b=2 c=3 d=4") ||
      !contains(spline, "seg2 at 10: a=5 b=6 c=7 d=8"))
    return 1;

  c.coeff_count = 2;
  const std::string line =
      model_text(FittingAlgo::MultiLine, c, Domain(0.0, 20.0));
  if (!contains(line, "seg1 at 0: k=1 b=2") ||
      !contains(line, "seg2 at 10: k=5 b=6"))
    return 1;

  c.degree = 5;
  c.coeff_count = 6;
  c.segments[0].coeffs[4] = 9.0f;
  c.segments[0].coeffs[5] = 10.0f;
  const std::string poly =
      model_text(FittingAlgo::Poly, c, Domain(0.0, 20.0));
  if (!contains(poly, "seg1 at 0: a=1 b=2 c=3 d=4 e=9 f=10"))
    return 1;
  if (poly.find("*dx^") != std::string::npos)
    return 1;

  Coefficients scalar = {};
  scalar.scalar_count = 5;
  for (int i = 0; i < 5; ++i)
    scalar.scalars[i] = float(i + 1);
  const std::string logistic =
      model_text(FittingAlgo::Logist5P, scalar, Domain(1.0, 10.0));
  if (!contains(logistic, "StandardLogistic5P") ||
      !contains(logistic, "a=1") || !contains(logistic, "b=2") ||
      !contains(logistic, "c=3") || !contains(logistic, "d=4") ||
      !contains(logistic, "e=5"))
    return 1;

  std::puts("PASS");
  return 0;
}
