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
