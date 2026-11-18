#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
lib="$root/src/database/calibfit"
g++ -std=c++11 -pedantic-errors -Wall -Wextra -O1 -g \
    -fno-exceptions -fno-rtti -fsanitize=address,undefined \
    -I"$root/src" "$root/tests/portable/CalibPortableTest.cpp" \
    "$lib/iface/CalibEngine.cpp" "$lib/iface/ModelFactory.cpp" \
    "$lib/solvers/Dense.cpp" "$lib/solvers/LevenbergMarquardt.cpp" \
    "$lib/solvers/Piecewise.cpp" -o "$work/hill-test"
"$work/hill-test"

# Portable contracts and real-measurement regression gates (no Qt/protobuf).
for suite in CalibrationContractTest ModelDomainContractTest NonlinearDiagnosticsTest \
             NonlinearAccuracyTest FourParameterRegressionTest Exp5PRegressionTest \
             ELISASigmoidRegressionTest ELISAHillRegressionTest \
             ELISA4CompatibilityTest ELISAPolynomialRegressionTest \
             ConcentrationResolutionRegressionTest Richards5PRegressionTest; do
    g++ -std=c++11 -pedantic-errors -Wall -Wextra -O1 -g \
        -fno-exceptions -fno-rtti -fsanitize=address,undefined \
        -I"$root/src" "$root/tests/portable/$suite.cpp" \
        "$lib/iface/CalibEngine.cpp" "$lib/iface/ModelFactory.cpp" \
        "$lib/solvers/Dense.cpp" "$lib/solvers/LevenbergMarquardt.cpp" \
        "$lib/solvers/Piecewise.cpp" -o "$work/$suite"
    "$work/$suite"
done

# Reproduce thousands of unique subsets from pinned, real-world measurements
# against every production fitting model (24 configurations for 13 enums).
g++ -std=c++11 -pedantic-errors -Wall -Wextra -O2 -fno-exceptions -fno-rtti \
    -I"$root/src" "$root/tests/portable/RealDataAudit.cpp" \
    "$lib/iface/CalibEngine.cpp" "$lib/iface/ModelFactory.cpp" \
    "$lib/solvers/Dense.cpp" "$lib/solvers/LevenbergMarquardt.cpp" \
    "$lib/solvers/Piecewise.cpp" -o "$work/real-data-audit"
python3 "$root/tools/audit-real-data.py" --cases 4000 \
    | "$work/real-data-audit" "$@"
