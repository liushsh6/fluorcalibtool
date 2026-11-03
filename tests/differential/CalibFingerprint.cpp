// Black-box calibration fingerprint.
//
// The same source is compiled against the pre-refactor baseline and the working
// tree (see tools/calib-diff.sh), so it may only use PcModelAdapter's public
// API. It follows CalibPageWgt: set the range, fit, save, reload, then evaluate.
#include CALIB_ADAPTER_HEADER

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

using calibfit::FittingAlgo;
using calibfit::PcModelAdapter;

namespace {

typedef std::vector<double> Doubles;

struct Case {
  std::string name;
  int algo;
  double low, high;
  Doubles x, y, knots;
  unsigned degree;
};

const int kModelCount = 13;
const int kFirstSegmentedModel = 11;

double referenceCurve(FittingAlgo algo, double x) {
  const double l = std::log(x), p = std::pow(x, 1.2);
  switch (algo) {
    case FittingAlgo::Linear: return 4. + 1.2 * x;
    case FittingAlgo::Log: return 3. + 2. * l;
    case FittingAlgo::Exp: return 2. * std::exp(.012 * x);
    case FittingAlgo::Power: return 3. * std::pow(x, .6);
    case FittingAlgo::Hill:
      return 160. * std::pow(x, 1.4) / (std::pow(20., 1.4) + std::pow(x, 1.4));
    case FittingAlgo::Logist3P: return 180. / (1. + 5. * std::exp(-.045 * x));
    case FittingAlgo::Logist4P: return 4. + 146. / (1. + std::pow(x / 20., 1.5));
    case FittingAlgo::Logist5P:
      return 4. + 150. / (1. + std::exp(-(-2. + l + .01 * x)));
    case FittingAlgo::Exp5P:
      return 2. + 1.2 * std::exp(.7 * l + .02 * l * l + .002 * l * l * l);
    case FittingAlgo::MMF: return (500. + 150. * p) / (100. + p);
    case FittingAlgo::SplineCubic: return 3. + 2. * x;
    case FittingAlgo::MultiLine:
      return 4. + x + .5 * std::max(0., x - 8.) + .2 * std::max(0., x - 32.);
    case FittingAlgo::Poly:
      return 2. + .5 * x + .001 * x * x +
             .0004 * std::pow(std::max(0., x - 8.), 2.) +
             .0002 * std::pow(std::max(0., x - 32.), 2.);
  }
  return std::numeric_limits<double>::quiet_NaN();
}

double risingCurve(FittingAlgo algo, double x) {
  if (algo == FittingAlgo::Logist4P)
    return 4. + 146. * std::pow(x / 20., 1.5) / (1. + std::pow(x / 20., 1.5));
  if (algo == FittingAlgo::Poly) return 2. + .5 * x + .001 * x * x;
  return referenceCurve(algo, x);
}

const double kSweepX[] = {1., 2., 4., 8., 16., 32., 64., 128.};
const std::size_t kSweepCount = sizeof(kSweepX) / sizeof(kSweepX[0]);

// A decreasing response mirrors the rising one above its maximum.
double sweepCurve(FittingAlgo algo, double x, bool descending) {
  if (!descending) return risingCurve(algo, x);
  double top = 0.0;
  for (std::size_t i = 0; i < kSweepCount; ++i)
    top = std::max(top, risingCurve(algo, kSweepX[i]));
  return top * 1.05 - risingCurve(algo, x);
}

double ripple(double ideal, std::size_t i, int variant) {
  const double offset = double(int((i * 13 + variant * 7) % 7) - 3);
  const double scale = variant == 1 ? .0004 : variant == 2 ? .002 : .01;
  return variant == 0 ? ideal : ideal * (1. + scale * offset);
}

Doubles defaultKnots(int algo) {
  Doubles knots;
  if (algo >= kFirstSegmentedModel) {
    knots.push_back(8.);
    knots.push_back(32.);
  }
  return knots;
}

std::string label(const char *group, int algo, int a, int b) {
  char text[64];
  std::snprintf(text, sizeof(text), "%s-%d-%d-%d", group, algo, a, b);
  return text;
}

void addReferenceCases(std::vector<Case> &cases) {
  for (int algo = 1; algo <= kModelCount; ++algo) {
    for (int v = 0; v < 5; ++v) {
      Case c;
      c.name = label("reference", algo, v, 0);
      c.algo = algo;
      c.low = 1.;
      c.high = 128.;
      c.knots = defaultKnots(algo);
      c.degree = 2;
      for (std::size_t i = 0; i < kSweepCount; ++i) {
        const double ideal = referenceCurve(FittingAlgo(algo), kSweepX[i]);
        const double offset = double(int((i * 13 + v * 7) % 7) - 3);
        c.x.push_back(kSweepX[i]);
        c.y.push_back(v == 0   ? ideal
                      : v == 1 ? ideal * (1. + .0004 * offset)
                      : v == 2 ? ideal + .02 * offset
                      : v == 3 ? ideal * (1. + .002 * offset)
                               : ideal + .01 * double(i));
      }
      cases.push_back(c);
    }
  }
}

void addStressCases(std::vector<Case> &cases) {
  std::uint32_t state = 0x50c43a91u;
  const auto next = [&state]() -> std::uint32_t {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  };
  for (int algo = 1; algo <= kModelCount; ++algo) {
    for (int trial = 0; trial < 48; ++trial) {
      const std::size_t n = 5 + (next() % 12);
      const double step =
          (.25 + double(next() % 100u) / 45.) / (trial % 9 == 0 ? 8. : 1.);
      Case c;
      c.name = label("stress", algo, trial, 0);
      c.algo = algo;
      for (std::size_t i = 0; i < n; ++i) {
        const double x = (i + 1) * step;
        const double ideal = referenceCurve(FittingAlgo(algo), x);
        const double offset = double(int(next() % 19u) - 9);
        const double noise = trial % 5 == 0   ? .0001
                             : trial % 5 == 1 ? .001
                             : trial % 5 == 2 ? .01
                             : trial % 5 == 3 ? .003
                                              : .0;
        double y = ideal * (1. + noise * offset / 9.);
        if (trial % 7 == 0) y += noise * offset;
        if (trial % 11 == 0) y = ideal;
        c.x.push_back(x);
        c.y.push_back(y);
      }
      c.low = c.x.front();
      c.high = c.x.back();
      if (algo >= kFirstSegmentedModel) {
        c.knots.push_back(c.x[n / 3]);
        c.knots.push_back(c.x[2 * n / 3]);
      }
      c.degree = algo == 13 ? 2u + unsigned(trial % 4) : 2u;
      cases.push_back(c);
    }
  }
}

Case sweepCase(const std::string &name, int algo, bool descending, int v) {
  Case c;
  c.name = name;
  c.algo = algo;
  c.low = 1.;
  c.high = 128.;
  c.knots = defaultKnots(algo);
  c.degree = 2;
  for (std::size_t i = 0; i < kSweepCount; ++i) {
    c.x.push_back(kSweepX[i]);
    c.y.push_back(
        ripple(sweepCurve(FittingAlgo(algo), kSweepX[i], descending), i, v));
  }
  return c;
}

void addSweepCases(std::vector<Case> &cases) {
  const double ranges[][2] = {{1, 128}, {0, 256}, {0, 100}, {2, 64}, {0, 0}};
  for (int algo = 1; algo <= kModelCount; ++algo)
    for (int dir = 0; dir < 2; ++dir)
      for (int v = 0; v < 4; ++v)
        for (int r = 0; r < 5; ++r) {
          Case c = sweepCase(label("sweep", algo, dir, v * 10 + r), algo,
                             dir != 0, v);
          c.low = ranges[r][0];
          c.high = ranges[r][1];
          cases.push_back(c);
        }
}

// The calibration table is not sorted before fitting.
void addReversedCases(std::vector<Case> &cases) {
  for (int algo = 1; algo <= kModelCount; ++algo)
    for (int dir = 0; dir < 2; ++dir)
      for (int v = 1; v <= 3; v += 2) {
        Case c = sweepCase(label("rev", algo, dir, v), algo, dir != 0, v);
        std::reverse(c.x.begin(), c.x.end());
        std::reverse(c.y.begin(), c.y.end());
        cases.push_back(c);
      }
}

// A blank calibrator at x=0, as stored in real project databases.
void addBlankCases(std::vector<Case> &cases) {
  for (int algo = 1; algo <= kModelCount; ++algo)
    for (int dir = 0; dir < 2; ++dir)
      for (int v = 0; v < 4; ++v) {
        Case c = sweepCase(label("blank", algo, dir, v), algo, dir != 0, v);
        c.low = 0.;
        c.x.insert(c.x.begin(), 0.);
        c.y.insert(c.y.begin(), sweepCurve(FittingAlgo(algo), .01, dir != 0));
        cases.push_back(c);
      }
}

// Line format: name algo low high degree knotCount knots... pointCount x y ...
void addFileCases(const char *path, std::vector<Case> &cases) {
  std::ifstream input(path);
  if (!input) {
    std::fprintf(stderr, "Unable to read %s\n", path);
    std::exit(2);
  }
  const auto number = [&input]() -> double {
    std::string token;
    input >> token;
    return std::strtod(token.c_str(), nullptr);
  };
  std::string name;
  while (input >> name) {
    Case c;
    c.name = name;
    c.algo = int(number());
    c.low = number();
    c.high = number();
    c.degree = unsigned(number());
    for (int i = int(number()); i > 0; --i) c.knots.push_back(number());
    for (int i = int(number()); i > 0; --i) {
      c.x.push_back(number());
      c.y.push_back(number());
    }
    cases.push_back(c);
  }
}

void printList(const char *field, const Doubles &inputs, const Doubles &values) {
  std::printf(" %s=", field);
  for (std::size_t i = 0; i < inputs.size(); ++i)
    std::printf("%a:%a;", inputs[i], values[i]);
}

void printHex(const char *field, const std::string &text) {
  std::printf(" %s=", field);
  for (std::size_t i = 0; i < text.size(); ++i)
    std::printf("%02x", unsigned(static_cast<unsigned char>(text[i])));
}

Doubles forwardInputs(const Case &c) {
  const double fixed[] = {-1., 0., .5, 1., 3., 10., 50., 100., 128., 200., 1000.};
  Doubles inputs(fixed, fixed + sizeof(fixed) / sizeof(fixed[0]));
  inputs.insert(inputs.end(), c.x.begin(), c.x.end());
  return inputs;
}

Doubles inverseInputs(const Case &c) {
  const double lo = *std::min_element(c.y.begin(), c.y.end());
  const double hi = *std::max_element(c.y.begin(), c.y.end());
  const double fixed[] = {-1.,      0.,
                          lo - 50., lo,
                          .75 * lo + .25 * hi, .5 * (lo + hi),
                          .25 * lo + .75 * hi, hi,
                          hi + 50.};
  Doubles inputs(fixed, fixed + sizeof(fixed) / sizeof(fixed[0]));
  inputs.insert(inputs.end(), c.y.begin(), c.y.end());
  return inputs;
}

void run(const Case &c) {
  const FittingAlgo algo = static_cast<FittingAlgo>(c.algo);
  PcModelAdapter fitted;
  fitted.setDomain(c.low, c.high);
  const bool ok = fitted.fit(algo, c.x, c.y, c.knots, c.degree);
  std::printf("case=%s algo=%d low=%a high=%a ok=%d", c.name.c_str(), c.algo,
              c.low, c.high, int(ok));
  if (!ok) {
    std::printf("\n");
    return;
  }
  std::vector<std::uint8_t> bytes;
  const bool saved = fitted.serialize(bytes);
  std::printf(" saved=%d saveR=%a", int(saved), fitted.calculate_deviation_r());

  PcModelAdapter loaded;
  const bool isLoaded = saved && loaded.create(algo, bytes);
  std::printf(" loaded=%d", int(isLoaded));
  if (!isLoaded) {
    std::printf("\n");
    return;
  }
  // FittingPo persists the range as float.
  loaded.setDomain(float(c.low), float(c.high));
  loaded.setPoint(c.x, c.y);
  std::printf(" reloadR=%a", loaded.calculate_deviation_r());

  const Doubles xs = forwardInputs(c);
  Doubles ys;
  for (std::size_t i = 0; i < xs.size(); ++i) ys.push_back(loaded.forward(xs[i]));
  printList("fwd", xs, ys);

  const Doubles queries = inverseInputs(c);
  Doubles concentrations;
  for (std::size_t i = 0; i < queries.size(); ++i)
    concentrations.push_back(loaded.inverse(queries[i]));
  printList("inv", queries, concentrations);

  printHex("text", loaded.toString());
  std::printf("\n");
}

}  // namespace

int main(int argc, char **argv) {
  std::vector<Case> cases;
  addReferenceCases(cases);
  addStressCases(cases);
  addSweepCases(cases);
  addReversedCases(cases);
  addBlankCases(cases);
  if (argc > 1) addFileCases(argv[1], cases);
  for (std::size_t i = 0; i < cases.size(); ++i) run(cases[i]);
  return 0;
}
