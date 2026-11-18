// Validate independently proposed float32 scalar coefficients in production.
// Input: id algorithm n scalarCount [scalars...] [x y pairs...]
// Output: CANDIDATE id loaded domain_valid finite SSE n [predicted y...]
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/iface/CalibEngine.hpp"

namespace calibfit { namespace codec {
bool encode(const Coefficients &, std::uint8_t *, std::size_t, std::size_t *) {
  return false;
}
bool decode(const std::uint8_t *, std::size_t, Coefficients &) {
  return false;
}
} }

int main() {
  using namespace calibfit;
  std::cout << std::setprecision(17);
  std::string id;
  while (std::cin >> id) {
    int algorithm = 0, n = 0, scalarCount = 0;
    if (!(std::cin >> algorithm >> n >> scalarCount) || algorithm < 1 ||
        algorithm > 10 || n < 2 || n > int(Limits::max_points) ||
        scalarCount < 1 || scalarCount > int(Limits::max_scalars)) {
      std::cerr << "bad candidate metadata for " << id << "\n";
      return 2;
    }
    double values[Limits::max_scalars] = {};
    double x[Limits::max_points] = {}, y[Limits::max_points] = {};
    for (int i = 0; i < scalarCount; ++i)
      if (!(std::cin >> values[i])) return 2;
    for (int i = 0; i < n; ++i)
      if (!(std::cin >> x[i] >> y[i]) || !std::isfinite(x[i]) ||
          !std::isfinite(y[i])) return 2;

    Coefficients coefficients{};
    set_scalars(coefficients, values, scalarCount);
    CalibEngine engine;
    const bool loaded = engine.load(static_cast<FittingAlgo>(algorithm),
                                    coefficients);
    const Domain domain(*std::min_element(x, x+n),
                        *std::max_element(x, x+n));
    engine.setDomain(domain.low, domain.high);
    const bool domainValid = loaded && engine.valid_on_domain(domain);
    bool finite = loaded;
    double predictions[Limits::max_points] = {};
    double sse = std::numeric_limits<double>::quiet_NaN();
    if (loaded) {
      sse = 0;
      for (int i = 0; i < n; ++i) {
        predictions[i] = engine.forward(x[i]);
        const double error = predictions[i]-y[i];
        sse += error*error;
        finite = finite && std::isfinite(predictions[i]);
      }
      for (int i = 0; i <= 1024; ++i) {
        const double at = domain.low+(domain.high-domain.low)*double(i)/1024.;
        finite = finite && std::isfinite(engine.forward(at));
      }
      if (!std::isfinite(sse)) finite = false;
    }
    std::cout << "CANDIDATE " << id << " " << int(loaded) << " "
              << int(domainValid) << " " << int(finite) << " " << sse
              << " " << (loaded ? n : 0);
    if (loaded)
      for (int i = 0; i < n; ++i) std::cout << " " << predictions[i];
    std::cout << "\n";
  }
  return std::cin.eof() ? 0 : 2;
}
