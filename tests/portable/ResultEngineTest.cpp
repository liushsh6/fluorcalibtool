#include <cmath>
#include <cstdio>
#include "database/calibfit/result/ResultEngine.hpp"
using namespace calibfit::result;
struct Increasing {
  double forward(double x) const { return x * 2.0 + 1.0; }
  double inverse(double y) const { return (y - 1.0) / 2.0; }
};
struct Decreasing {
  double forward(double x) const { return 101.0 - 2.0 * x; }
  double inverse(double y) const { return (101.0 - y) / 2.0; }
};
int main() {
  const Range intervals[] = {{0, 10, true}, {10, 20, false}};
  const auto at = evaluate(Increasing{}, 21, 0, 20, intervals, 2);
  const auto below = evaluate(Increasing{}, 0, 0, 20, intervals, 2);
  const auto above = evaluate(Decreasing{}, 0, 0, 20, intervals, 2);
  const auto reverse = evaluate(Decreasing{}, 81, 0, 20, intervals, 2);
  const auto none = evaluate(Increasing{}, 39, 0, 20, intervals, 1);
  if (at.status != Status::Valid || at.isNormal ||
      at.concentration != 10 || below.status != Status::BelowMeasuringRange ||
      above.status != Status::AboveMeasuringRange ||
      reverse.status != Status::Valid || reverse.concentration != 10 ||
       reverse.isNormal ||
      none.status != Status::NotClassified) {
    std::puts("ResultEngineTest FAILED");
    return 1;
  }
  std::puts("ResultEngineTest PASS");
  return 0;
}
