// Text bridge for independent SciPy/NumPy fitting-oracle comparisons.
// Each input line: id algorithm n degree knotCount [knots...] [x y pairs...]
// Output: RESULT id fitted status iterations scalar_count [scalars...] n [predicted y...]
// Keep this standalone: no Qt, wire code, heap-limited production model changes.
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/iface/CalibEngine.hpp"

namespace calibfit {
namespace codec {
bool encode(const Coefficients &, std::uint8_t *, std::size_t, std::size_t *) {
  return false;
}
bool decode(const std::uint8_t *, std::size_t, Coefficients &) {
  return false;
}
}  // namespace codec
}  // namespace calibfit

int main() {
  using namespace calibfit;
  std::cout << std::setprecision(17);
  std::string id;
  int algorithm, n, degree, knots;
  while (std::cin >> id >> algorithm >> n >> degree >> knots) {
    if (n < 2 || n > int(Limits::max_points) || knots < 0 ||
        knots > 3 || degree < 0 || degree > 5) {
      std::cerr << "bad sample metadata for " << id << "\n";
      return 2;
    }
    double cuts[3] = {}, x[Limits::max_points] = {}, y[Limits::max_points] = {};
    for (int i = 0; i < knots; ++i)
      if (!(std::cin >> cuts[i])) return 2;
    for (int i = 0; i < n; ++i)
      if (!(std::cin >> x[i] >> y[i])) return 2;

    FitOptions options;
    options.degree = unsigned(degree);
    options.knot_count = std::size_t(knots);
    options.knots = knots ? cuts : nullptr;
    CalibEngine engine;
    FitDiagnostics diag;
    const bool ok = engine.fit(static_cast<FittingAlgo>(algorithm), x, y,
                               std::size_t(n), options, &diag);
    const unsigned scalarCount =
        ok ? unsigned(engine.coefficients().scalar_count) : 0;
    std::cout << "RESULT " << id << " " << int(ok) << " "
              << int(diag.status) << " " << diag.iterations << " "
              << scalarCount;
    for (unsigned i = 0; i < scalarCount; ++i)
      std::cout << " " << engine.coefficients().scalars[i];
    std::cout << " " << (ok ? n : 0);
    if (ok)
      for (int i = 0; i < n; ++i)
        std::cout << " " << engine.forward(x[i]);
    std::cout << "\n";
  }
  if (!std::cin.eof()) {
    std::cerr << "truncated measured case\n";
    return 2;
  }
  return 0;
}
