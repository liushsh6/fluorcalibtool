// Prints the encoded coefficients of every model. tools/verify-calibfit.sh builds
// this once per backend and requires identical output, so bytes written by the
// PC decode unchanged on firmware.
#include <cstdio>

#include "database/calibfit/codec/ModelCodec.hpp"

namespace {

using namespace calibfit;

Coefficients scalarCase(int count, float base) {
  Coefficients c = Coefficients();
  c.scalar_count = std::uint8_t(count);
  for (int i = 0; i < count; ++i)
    c.scalars[i] = i == 1 ? 0.0f : base * float(i + 1) - 1.5f;
  return c;
}

Coefficients segmentCase(int segments, int coefficients, int degree,
                         float base) {
  Coefficients c = Coefficients();
  c.segment_count = std::uint8_t(segments);
  c.coeff_count = std::uint8_t(coefficients);
  c.degree = std::uint8_t(degree);
  for (int i = 0; i < segments; ++i) {
    c.segments[i].x0 = i == 0 ? 0.0f : base * float(i);
    for (int j = 0; j < coefficients; ++j)
      c.segments[i].coeffs[j] = j == 1 ? 0.0f : base * float(i + j) + 0.25f;
  }
  return c;
}

bool sameCoefficients(const Coefficients &a, const Coefficients &b) {
  if (a.scalar_count != b.scalar_count || a.segment_count != b.segment_count ||
      a.coeff_count != b.coeff_count || a.degree != b.degree)
    return false;
  for (int i = 0; i < a.scalar_count; ++i)
    if (a.scalars[i] != b.scalars[i])
      return false;
  for (int i = 0; i < a.segment_count; ++i) {
    if (a.segments[i].x0 != b.segments[i].x0)
      return false;
    for (int j = 0; j < a.coeff_count; ++j)
      if (a.segments[i].coeffs[j] != b.segments[i].coeffs[j])
        return false;
  }
  return true;
}

bool print(const Coefficients &c) {
  std::uint8_t bytes[Limits::max_proto_bytes];
  std::size_t size = 0;
  if (!codec::encode(c, bytes, sizeof(bytes), &size))
    return false;
  for (std::size_t i = 0; i < size; ++i)
    std::printf("%02x", unsigned(bytes[i]));
  std::printf("\n");

  Coefficients decoded = Coefficients();
  return codec::decode(bytes, size, decoded) && sameCoefficients(c, decoded);
}

} // namespace

int main() {
  bool ok = true;
  for (int variant = 1; variant <= 4; ++variant) {
    const float base = 1.75f * float(variant);
    for (int count = 2; count <= int(Limits::max_scalars); ++count)
      ok = print(scalarCase(count, base)) && ok;
    ok = print(segmentCase(15, 4, 0, base)) && ok; // Spline
    ok = print(segmentCase(12, 2, 0, base)) && ok; // MultiLine
    for (int degree = 2; degree <= 5; ++degree)
      ok = print(segmentCase(12, degree + 1, degree, base)) && ok; // Poly
  }
  return ok ? 0 : 1;
}
