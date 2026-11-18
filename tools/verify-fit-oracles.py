#!/usr/bin/env python3
"""Independent fit-accuracy audit for the production C++ calibration engine.

Run from the repository root:
    python3 tools/verify-fit-oracles.py

Dependencies: g++, numpy, scipy. No internet access required: original measured
samples below are reproduced from Rdatasets commit
1dcc2bf5f955cc1224a3e1307256e1fe86b68dae:
  csv/datasets/{Puromycin,Orange,Indometh}.csv

Unlike check-hill.sh, this is an accuracy INVESTIGATION, not a green/red
production acceptance test. Fit rejection and an SSE gap are reported rather
than automatically called bugs: model domain/constraints may differ.
"""
import argparse
import math
import subprocess
import tempfile
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from scipy.optimize import least_squares
from scipy.special import expit

ROOT = Path(__file__).resolve().parents[1]
LIB = ROOT / "src/database/calibfit"

ALGOS = {
    "Linear": 1, "Log": 2, "Exp": 3, "Power": 4, "Hill": 5,
    "Logist3P": 6, "Logist4P": 7, "Logist5P": 8, "Exp5P": 9,
    "MMF": 10, "SplineCubic": 11, "MultiLine": 12, "Poly": 13,
}


@dataclass
class Case:
    name: str
    model: str
    x: np.ndarray
    y: np.ndarray
    degree: int = 2
    cuts: tuple = ()


def c(name, model, x, y, degree=2, cuts=()):
    return Case(name, model, np.asarray(x, dtype=float),
                np.asarray(y, dtype=float), degree, tuple(cuts))


def generated_cases():
    # Measured X coordinates are independent of the model. Reference Y values
    # come from each mathematical formula, not from the C++ implementation.
    x = np.array([1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 40, 48, 64, 96, 128.])
    L = np.log(x)
    with np.errstate(over="raise", invalid="raise"):
        data = [
            c("Linear_exact", "Linear", x, 4 + 1.2*x),
            c("Log_exact", "Log", x, 3 + 2*L),
            c("Exp_exact", "Exp", x, 2*np.exp(.012*x)),
            c("Power_exact", "Power", x, 3*x**.6),
            c("Hill_exact", "Hill", x, 160*x**1.4/(20**1.4+x**1.4)),
            c("Logist3P_exact", "Logist3P", x,
              180*expit(.045*x-math.log(5))),
            c("Logist4P_exact", "Logist4P", x,
              4+146/(1+(x/20)**1.5)),
            c("Logist5P_exact", "Logist5P", x,
              4+150/(1+(x/20)**1.3)**.7),
            c("Exp5P_exact", "Exp5P", x,
              2+1.2*np.exp(.7*L+.02*L*L+.002*L**3)),
            c("MMF_exact", "MMF", x,
              (500+150*x**1.2)/(100+x**1.2)),
        ]
    t = (x-x[0])/(x[-1]-x[0])
    for knots in [(), (8.,), (8., 32.)]:
        cuts = np.array(knots, dtype=float)
        kt = (cuts-x[0])/(x[-1]-x[0])
        spline = 2+4*t+.2*t*t+.05*t**3
        for j, q in enumerate(kt):
            spline = spline+(0.2/(j+1))*np.maximum(t-q, 0)**3
        data.append(c("SplineCubic-%d_exact"%(len(knots)+1),
                      "SplineCubic", x, spline, cuts=knots))
        linear = 4+x+.5*np.maximum(x-8, 0)
        if len(knots) == 0:
            linear = 4+x
        elif len(knots) == 2:
            linear = linear+.2*np.maximum(x-32, 0)
        data.append(c("MultiLine-%d_exact"%(len(knots)+1),
                      "MultiLine", x, linear, cuts=knots))
    for degree in (2, 3, 4, 5):
        for knots in ((), (32.,) if degree == 5 else (8.,)):
            polynomial = 2+3*t
            for k in range(2, degree+1):
                polynomial += (0.2/(k-1))*t**k
            for cut in knots:
                q = (cut-x[0])/(x[-1]-x[0])
                polynomial += .08*np.maximum(t-q, 0)**degree
            data.append(c("Poly%d-%d_exact"%(degree, len(knots)+1),
                          "Poly", x, polynomial, degree, knots))
    assert len(data) == 24
    return data


def measured_cases():
    # Exact data rows/replicate means from cited pinned Rdatasets CSVs.
    return [
        c("Puromycin_treated", "Exp5P",
          [.02,.06,.11,.22,.56,1.1], [61.5,102,131,155.5,196,203.5]),
        c("Orange_Tree1_exp5", "Exp5P",
          [118,484,664,1004,1231,1372,1582],
          [30,58,87,115,120,142,145]),
        c("Indometh_Subject1_3p", "Logist3P",
          [.25,.5,.75,1,1.25,2,3,4,5,6,8],
          [1.5,.94,.78,.48,.37,.19,.12,.11,.08,.07,.05]),
        c("Orange_Tree1_3p", "Logist3P",
          [118,484,664,1004,1231,1372,1582],
          [30,58,87,115,120,142,145]),
    ] + [
        c("%s_%s" % (label, model), model, xs, ys)
        for label, xs, ys in [
            ("Puromycin_treated", [.02,.06,.11,.22,.56,1.1],
             [61.5,102,131,155.5,196,203.5]),
            ("Orange_Tree1", [118,484,664,1004,1231,1372,1582],
             [30,58,87,115,120,142,145]),
        ]
        for model in ("Hill", "Logist4P", "Logist5P", "MMF")
    ]



def adversarial_cases():
    # A strictly monotone, perfectly noiseless member of the five-parameter
    # Exp5P family, with e=2 but y(x_min)=5. Fixing e=y(x_min) is not generally
    # compatible with these five-parameter equations.
    x = np.arange(1, 13, dtype=float)
    L = np.log(x)
    y = 2+3*np.exp(.55*L+.025*L*L-.005*L**3)
    return [c("Exp5P_planted_12", "Exp5P", x, y)]


def conditioning_cases():
    # Deliberately ill-conditioned 5th-degree truncated-power basis.
    # The near-left knot 8 generates a nearly dependent x^5 basis column
    # over a [1,128] range. It is not a failed math/oracle accuracy case.
    x = np.array([1,2,3,4,6,8,12,16,24,32,40,48,64,96,128.])
    t = (x-x.min())/(x.max()-x.min())
    cut = (8.-x.min())/(x.max()-x.min())
    y = 2+3*t
    for k in range(2,6):
        y += (.2/(k-1))*t**k
    y += .08*np.maximum(t-cut,0)**5
    return [c("Poly5-2_ill_conditioned", "Poly", x, y, 5, (8.,))]


def _compile_bridge(directory, source, name):
    dest = Path(directory)/name
    cmd = ["g++", "-std=c++11", "-O2", "-Wall", "-Wextra",
           "-pedantic-errors", "-fno-exceptions", "-fno-rtti",
           "-I"+str(ROOT/"src"),
           str(ROOT/"tests/portable"/source)]
    cmd += [str(LIB/p) for p in
            ["iface/CalibEngine.cpp", "iface/ModelFactory.cpp",
             "solvers/Dense.cpp", "solvers/LevenbergMarquardt.cpp",
             "solvers/Piecewise.cpp"]]
    subprocess.run(cmd+["-o", str(dest)], check=True)
    return dest


def compile_probe(directory):
    return _compile_bridge(directory, "FitOracleBridge.cpp", "fit-oracle-bridge")


def compile_candidate_probe(directory):
    """Compile the production float32 coefficient/domain validation bridge."""
    return _compile_bridge(directory, "FitCandidateBridge.cpp",
                           "fit-candidate-bridge")


def candidate_results(probe, candidates):
    """Validate [(Case, wire_values)] in production without re-fitting.

    Rejected coefficients/domains are diagnostic results, not process errors.
    Inputs must name one of the ten scalar model families; the C++ bridge
    stores coefficients as float32 and checks 1025 points across the full
    sample domain in addition to the model's analytic domain contract.
    """
    candidates = list(candidates)
    expected = {}
    inputs = []
    for case, values in candidates:
        if case.name in expected or not case.name or any(
                char.isspace() for char in case.name):
            raise ValueError("duplicate or invalid candidate id: "+case.name)
        values = list(map(float, values))
        if not 1 <= ALGOS[case.model] <= 10:
            raise ValueError("candidate bridge requires a scalar model")
        args = [case.name, ALGOS[case.model], len(case.x), len(values), *values]
        for x, y in zip(case.x, case.y):
            args.extend((float(x), float(y)))
        inputs.append(" ".join(map(str, args)))
        expected[case.name] = case
    proc = subprocess.run([str(probe)], input="\n".join(inputs)+
                          ("\n" if inputs else ""), text=True,
                          capture_output=True, check=True)
    results = {}
    for line in proc.stdout.splitlines():
        fields = line.split()
        if len(fields) < 7 or fields[0] != "CANDIDATE":
            raise RuntimeError("invalid C++ candidate output: "+line)
        name = fields[1]
        if name not in expected or name in results:
            raise RuntimeError("unexpected or duplicated candidate: "+name)
        flags = tuple(map(int, fields[2:5]))
        if any(value not in (0, 1) for value in flags):
            raise RuntimeError("invalid C++ candidate flags: "+line)
        loaded, domain_valid, finite = map(bool, flags)
        sse = float(fields[5])
        count = int(fields[6])
        pred = np.array([float(value) for value in fields[7:]])
        if len(pred) != count or count != (len(expected[name].x) if loaded else 0):
            raise RuntimeError("truncated C++ candidate prediction: "+name)
        if (domain_valid or finite) and not loaded:
            raise RuntimeError("invalid C++ candidate readiness: "+name)
        if finite and (not np.all(np.isfinite(pred)) or not math.isfinite(sse)):
            raise RuntimeError("invalid C++ candidate finite result: "+name)
        results[name] = dict(loaded=loaded, domain_valid=domain_valid,
                             finite=finite, sse=sse if math.isfinite(sse) else None,
                             pred=pred)
    if set(results) != set(expected):
        raise RuntimeError("the C++ candidate probe omitted a case")
    return results


def production_results(probe, cases):
    inputs = []
    for case in cases:
        args = [case.name, ALGOS[case.model], len(case.x),
                case.degree, len(case.cuts)]
        args += list(case.cuts)
        for x, y in zip(case.x, case.y):
            args += [float(x), float(y)]
        inputs.append(" ".join(map(str, args)))
    proc = subprocess.run([str(probe)], input="\n".join(inputs)+"\n",
                          text=True, capture_output=True, check=True)
    result = {}
    for line in proc.stdout.splitlines():
        a = line.split()
        if len(a) < 7 or a[0] != "RESULT":
            raise RuntimeError("invalid C++ probe output: "+line)
        name, ok, status, iterations, count = (
            a[1], int(a[2]), int(a[3]), int(a[4]), int(a[5]))
        i = 6
        coeff = np.array([float(v) for v in a[i:i+count]])
        i += count
        n = int(a[i])
        pred = np.array([float(v) for v in a[i+1:]])
        if len(pred) != n:
            raise RuntimeError("truncated C++ prediction for "+name)
        result[name] = (bool(ok), status, iterations, coeff, pred)
    if set(result) != {case.name for case in cases}:
        raise RuntimeError("the C++ probe omitted or duplicated a case")
    return result


def linear_oracle(case):
    x, y = case.x, case.y
    if case.model == "Linear":
        A = np.column_stack([x, np.ones_like(x)])
        return A @ np.linalg.lstsq(A, y, rcond=None)[0]
    if case.model == "Log":
        A = np.column_stack([np.ones_like(x), np.log(x)])
        return A @ np.linalg.lstsq(A, y, rcond=None)[0]
    if case.model in ("Exp", "Power"):
        A = np.column_stack([np.ones_like(x),
                             x if case.model=="Exp" else np.log(x)])
        z = np.linalg.lstsq(A, np.log(y), rcond=None)[0]
        return np.exp(A @ z)
    if case.model in ("MultiLine", "SplineCubic", "Poly"):
        t = (x-x.min())/(x.max()-x.min())
        degree = (1 if case.model=="MultiLine"
                  else 3 if case.model=="SplineCubic" else case.degree)
        knots = [(k-x.min())/(x.max()-x.min()) for k in case.cuts]
        A = np.column_stack(
            [t**k for k in range(degree+1)] +
            [np.maximum(t-k, 0)**degree for k in knots])
        return A @ np.linalg.lstsq(A, y, rcond=None)[0]
    return None


def exp5_curve(x, p):
    L = np.log(x)
    with np.errstate(over="ignore", invalid="ignore"):
        return p[4]+np.exp(p[0]+p[1]*L+p[2]*L*L+p[3]*L**3)


def exp5_reference(x, y):
    baseline = min(y)-.1*(max(y)-min(y))
    starts = [
        [math.log(max(y[-1]-baseline, .001)), .5, 0, 0, baseline],
        [math.log(max(np.median(y)-baseline, .001)), 1., 0, 0, baseline],
        [math.log(max(y[0]-baseline, .001)), .2, 0, 0, baseline],
    ]
    best = None
    for guess in starts:
        try:
            r = least_squares(lambda p: exp5_curve(x,p)-y, guess,
                              max_nfev=9000, xtol=1e-12, ftol=1e-12,
                              gtol=1e-12)
            if np.all(np.isfinite(r.fun)) and (
                best is None or r.cost < best.cost):
                best = r
        except ValueError:
            continue
    if best is None:
        raise RuntimeError("SciPy Exp5P reference did not produce a finite fit")
    return 2*best.cost, best.x


def logistic3_reference(x, y):
    # Reference permits signed c; production intentionally requires c > 0
    # and rejects decreasing measurements rather than fitting a falling 3P.
    # A, b remain positive. This is a different MODEL FAMILY when c < 0,
    # and therefore a diagnostic comparison, not an automatic bug verdict.
    best = None
    for c0 in (-2., -.1, .1, 2.):
        for b0 in (.3, 10.):
            for a0 in (max(y)*1.5, max(y)*10.):
                seed = [a0, math.log(b0), c0]
                try:
                    r = least_squares(
                        lambda p: p[0]*expit(p[2]*x-p[1])-y, seed,
                        bounds=([max(y),-35,-30],[max(y)*1e6,35,30]),
                        max_nfev=5000)
                    if np.all(np.isfinite(r.fun)) and (
                        best is None or r.cost < best.cost):
                        best = r
                except ValueError:
                    continue
    if best is None:
        raise RuntimeError("SciPy logistic reference failed")
    return 2*best.cost, best.x


def other_nonlinear_reference(case):
    """Raw-response SciPy least squares for the source model's actual formula.

    Constraints match source-model shape where practical: Hill a/c>0 and
    signed nonzero b, 4P c>0, MMF b/d>0, standard 5PL C/E>0 and B!=0.
    Multiple initializations reduce local-minimum artifacts but do not
    certify a global optimum.
    """
    x, y = case.x, case.y
    logx = np.log(x)
    middle = float(np.median(x))
    maximum = float(np.max(y))
    if case.model == "Hill":
        starts = [[math.log(maximum*scale), sign*slope, math.log(middle)]
                  for scale, slope in ((1.5, 1.5), (3., .6))
                  for sign in (1., -1.)]
        def f(p):
            return np.exp(p[0])*expit(p[1]*(logx-p[2]))
    elif case.model == "Logist4P":
        starts = [[y[0],1.5,math.log(middle),y[-1]],
                  [y[-1],-1.5,math.log(middle),y[0]]]
        def f(p):
            return p[3]+(p[0]-p[3])*expit(-p[1]*(logx-p[2]))
    elif case.model == "MMF":
        starts = [[y[0],y[-1],math.log(middle**1.5),math.log(1.5)],
                  [y[0]/2,y[-1]*1.5,math.log(middle**1.5),math.log(1.5)]]
        def f(p):
            return p[0]+(p[1]-p[0])*expit(np.exp(p[3])*logx-p[2])
    elif case.model == "Logist5P":
        # Coordinates A, signed B, log(C), D, log(E). These independent
        # five-parameter residuals do not profile out A/D like production.
        starts = [[a, sign*slope, math.log(middle), d, math.log(shape)]
                  for sign,a,d in ((1.,y[0],y[-1]),(-1.,y[-1],y[0]))
                  for slope in (.5,1.5)
                  for shape in (.5,1.,2.)]
        def f(p):
            return p[3]+(p[0]-p[3])*np.exp(
                -np.exp(p[4])*np.logaddexp(0.,p[1]*(logx-p[2])))
    else:
        raise ValueError(case.model)
    best = None
    for start in starts:
        try:
            r = least_squares(lambda p:f(p)-y,start,max_nfev=5000,
                              ftol=1e-11, xtol=1e-11, gtol=1e-11)
            if not np.all(np.isfinite(r.fun)):
                continue
            if case.model == "Logist5P":
                if r.x[1] == 0 or r.x[0] == r.x[3]:
                    continue
            if case.model == "Hill" and r.x[1] == 0:
                continue
            if best is None or r.cost < best.cost:
                best = r
        except (ValueError,OverflowError):
            continue
    return None if best is None else (2*best.cost,best.x)



def logistic3_positive_reference(x, y):
    """Independent raw-SSE minimum candidate under a,b,c>0 and a>=max(y).

    Uses logarithmic coordinates to enforce the same positive c and b
    family as the production implementation, NOT the signed-slope extension.
    The source algorithm has additional finite-precision/clamping rules.
    """
    ymax = float(np.max(y))
    if not (ymax > 0):
        return None
    starts = [(ymax*1.1, 1, 1e-6), (ymax*1.5, 5, .001),
              (ymax*2, 5, .045), (ymax*2, 10, .1),
              (ymax*5, 1, .005)]
    lower = np.log([ymax, 1e-12, 1e-6])
    upper = np.log([ymax*1e6, 1e12, 1e6])
    best = None
    def predicted(p):
        return np.exp(p[0])*expit(np.exp(p[2])*x-p[1])
    for a, b, slope in starts:
        start = np.clip(np.log([a, b, slope]), lower+1e-9, upper-1e-9)
        try:
            result = least_squares(lambda p: predicted(p)-y, start,
                                   bounds=(lower, upper), max_nfev=2000)
            if np.all(np.isfinite(result.fun)) and (
                best is None or result.cost < best.cost):
                best = result
        except (ValueError, OverflowError):
            continue
    return None if best is None else (2*best.cost, np.exp(best.x))


def exp5_nonnegative_baseline_reference(x, y):
    """Fit the unchanged five-parameter equation with 0<=e<min(y).

    On x>0 this permits a strictly positive amplitude. Also report the
    derivative sign throughout the measured interval: the reference only
    demonstrates a usable calibration curve when that sign is consistent.
    """
    minimum = float(np.min(y))
    if minimum <= 1e-8 or np.any(x <= 0):
        return None
    logx = np.log(x)
    lower = np.array([-40., -30., -30., -30., 0.])
    upper = np.array([40., 30., 30., 30., minimum-1e-10])
    def predicted(p):
        with np.errstate(over="ignore", invalid="ignore"):
            return p[4]+np.exp(p[0]+p[1]*logx+p[2]*logx**2+
                               p[3]*logx**3)
    best = None
    for e in [0., minimum*.25, minimum*.75, minimum*.98]:
        for slope in [.2, .7, 1.5]:
            start = [np.log(max(np.median(y)-e, .001)) -
                     slope*np.median(logx), slope, 0., 0., e]
            start = np.clip(start, lower+1e-9, upper-1e-9)
            try:
                result = least_squares(lambda p: predicted(p)-y, start,
                                       bounds=(lower,upper), max_nfev=4000)
                if np.all(np.isfinite(result.fun)) and (
                    best is None or result.cost < best.cost):
                    best = result
            except (ValueError, OverflowError):
                continue
    if best is None:
        return None
    p = best.x
    levels = np.linspace(logx.min(), logx.max(), 101)
    slope = p[1]+2*p[2]*levels+3*p[3]*levels**2
    monotone = bool(np.all(slope >= 0) or np.all(slope <= 0))
    return 2*best.cost, p, monotone


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--strict", action="store_true",
                        help="enforce nonlinear accuracy gates after production refit")
    args = parser.parse_args()
    cases = generated_cases()+measured_cases()+adversarial_cases()+conditioning_cases()
    with tempfile.TemporaryDirectory(prefix="fit-oracles-") as temporary:
        probe = compile_probe(temporary)
        results = production_results(probe, cases)

    print("NUMPY / SCIPY INDEPENDENT FIT ACCURACY AUDIT")
    print("SOURCE pinned Rdatasets commit 1dcc2bf5f955cc1224a3e1307256e1fe86b68dae")
    print("EXACT_CASES 24; MEASURED_CASES %d; ADVERSARIAL_CASES 1; ILL_CONDITIONED_CASES 1; model enums 13" % len(measured_cases()))
    print("NAME | STATUS | ORIGINAL_SSE | ORACLE_SSE | MAX_RESPONSE_DIFF | NOTE")
    matched = 0
    model_rejections = 0
    for case in generated_cases():
        ok, status, iterations, coeff, pred = results[case.name]
        if not ok:
            model_rejections += 1
            print("%s | REJECT(%d) | -- | -- | -- | model/optimizer rejected" %
                  (case.name,status))
            continue
        actual = float(np.dot(pred-case.y,pred-case.y))
        expected = linear_oracle(case)
        if expected is None:
            # The planted mathematical parameters are a valid independent
            # candidate with zero raw SSE on these noiseless samples.
            expected = case.y
        ideal = float(np.dot(expected-case.y,expected-case.y))
        gap = float(np.max(np.abs(pred-expected)))
        span = max(np.ptp(case.y), 1e-12)
        good = gap <= 1e-3*span
        if good:
            matched += 1
        print("%s | %s | %.9g | %.9g | %.9g | nrmse %.6g" %
              (case.name, "CLOSE" if good else "GAP",
               actual, ideal, gap, math.sqrt(actual/len(pred))/span))

    print("REFERENCE_DIVERGENCES (original-response SSE, not transformed loss)")
    for case in measured_cases()+adversarial_cases():
        ok,status,iters,coeff,pred = results[case.name]
        if not ok:
            # A rejected production fit can still have a good independent
            # mathematical solution. Do not hide the most useful comparison.
            if case.model == "Exp5P":
                candidate, params = exp5_reference(case.x, case.y)
                detail = "free-5P candidate SSE=%.9g, e=%.9g" % (
                    candidate,params[4])
            elif case.model == "Logist3P":
                candidate, params = logistic3_reference(case.x, case.y)
                detail = "signed-slope candidate SSE=%.9g, c=%.9g" % (
                    candidate,params[2])
            else:
                reference = other_nonlinear_reference(case)
                detail = ("no finite SciPy candidate" if reference is None
                          else "SciPy candidate SSE=%.9g" % reference[0])
            print("%s | REJECTED status=%d | %s" %
                  (case.name,status,detail))
            continue
        production_sse = float(np.dot(pred-case.y,pred-case.y))
        if case.model == "Exp5P":
            benchmark, q = exp5_reference(case.x,case.y)
            print("%s | production SSE=%.9g | SciPy free-5P SSE=%.9g"
                  " | ratio=%.6g | production_e=%.8g reference_e=%.8g" %
                  (case.name,production_sse,benchmark,
                   production_sse/max(benchmark,1e-15),coeff[4],q[4]))
        elif case.model == "Logist3P":
            benchmark, q = logistic3_reference(case.x,case.y)
            print("%s | production SSE=%.9g | SciPy signed-slope SSE=%.9g"
                  " | ratio=%.6g | production_c=%.8g reference_c=%.8g" %
                  (case.name,production_sse,benchmark,
                   production_sse/max(benchmark,1e-15),coeff[2],q[2]))
        else:
            result = other_nonlinear_reference(case)
            if result is None:
                print("%s | no finite monotone SciPy reference" % case.name)
                continue
            benchmark, _ = result
            print("%s | production SSE=%.9g | SciPy SSE=%.9g"
                  " | ratio=%.6g | iterations=%d" %
                  (case.name,production_sse,benchmark,
                   production_sse/max(benchmark,1e-15),iters))
    print("MATCHED_CONSTRAINTS (same source formula; raw-response SSE)")
    for case in cases:
        if case.model not in ("Logist3P", "Exp5P", "Logist5P"):
            continue
        if not (case.name.endswith("_exact") or
                case.name in ("Indometh_Subject1_3p",
                              "Orange_Tree1_3p",
                              "Puromycin_treated",
                              "Orange_Tree1_exp5",
                              "Exp5P_planted_12")):
            continue
        ok, status, iterations, coeff, pred = results[case.name]
        production_sse = float(np.dot(pred-case.y,pred-case.y)) if ok else None
        if case.model == "Logist3P":
            candidate = logistic3_positive_reference(case.x, case.y)
            if candidate is None:
                continue
            ref_sse, q = candidate
            print("%s | production=%s | positive-c SciPy SSE=%.9g"
                  " | c=%.9g" %
                  (case.name, "%.9g"%production_sse if ok else
                   "REJECT(%d)"%status, ref_sse, q[2]))
        elif case.model == "Exp5P":
            candidate = exp5_nonnegative_baseline_reference(case.x, case.y)
            if candidate is None:
                continue
            ref_sse, q, monotone = candidate
            print("%s | production=%s | nonnegative-e SciPy SSE=%.9g"
                  " | e=%.9g | monotone=%d" %
                  (case.name, "%.9g"%production_sse if ok else
                   "REJECT(%d)"%status, ref_sse, q[4], int(monotone)))
        else:
            reference = other_nonlinear_reference(case)
            if reference is None:
                continue
            ref_sse, q = reference
            monotone = bool(q[1] != 0 and q[0] != q[3])
            print("%s | production=%s | same-5P SciPy SSE=%.9g"
                  " | monotone=%d" %
                  (case.name, "%.9g"%production_sse if ok else
                   "REJECT(%d)"%status, ref_sse, int(monotone)))
    print("ILL_CONDITIONED_POLYNOMIAL (diagnostic, rejection allowed)")
    for case in conditioning_cases():
        ok,status,iters,coeff,pred = results[case.name]
        t = (case.x-case.x.min())/(case.x.max()-case.x.min())
        q = (case.cuts[0]-case.x.min())/(case.x.max()-case.x.min())
        matrix = np.column_stack([t**k for k in range(case.degree+1)]
                                 + [np.maximum(t-q,0)**case.degree])
        print("%s | status=%s | condition=%.6g | production SSE=%s" %
              (case.name, "ACCEPT" if ok else "REJECT(%d)"%status,
               np.linalg.cond(matrix),
               "%.9g"%float(np.dot(pred-case.y,pred-case.y))
               if ok else "--"))
    print("SUMMARY close_exact=%d/%d rejected_exact=%d" %
          (matched,len(generated_cases()),model_rejections))
    print("Interpret GAP or REJECT per model assumptions; do not merge a new"
          " fitting implementation based on this diagnostic alone.")
    if args.strict:
        failures = []
        for name in ("Logist3P_exact", "Logist5P_exact", "Exp5P_exact",
                     "Exp5P_planted_12"):
            case = next(c for c in cases if c.name == name)
            ok, status, _, _, pred = results[name]
            if not ok:
                failures.append("%s rejected, status=%d" % (name, status))
                continue
            span = max(float(np.ptp(case.y)), 1e-12)
            diff = float(np.max(np.abs(pred-case.y)))
            if diff > 1e-4 * span:
                failures.append("%s: max difference %.9g > 0.0001*span" %
                                (name, diff))
        thresholds = {
            "Puromycin_treated": 50.0,
            "Puromycin_treated_Logist5P": 40.0,
            "Orange_Tree1_exp5": 180.0,
            "Orange_Tree1_Logist5P": 175.0,
            "Orange_Tree1_3p": 200.0,
        }
        for name, maximum_sse in thresholds.items():
            case = next(c for c in cases if c.name == name)
            ok, status, _, _, pred = results[name]
            if not ok:
                failures.append("%s rejected, status=%d" % (name, status))
                continue
            sse = float(np.dot(pred-case.y, pred-case.y))
            if not sse < maximum_sse:
                failures.append("%s SSE %.9g >= %.9g" %
                                (name, sse, maximum_sse))
        print("STRICT_ACCURACY %s" %
              ("PASS" if not failures else "FAIL"))
        for failure in failures:
            print("  FAIL: "+failure)
        if failures:
            raise SystemExit(1)



if __name__ == "__main__":
    main()
