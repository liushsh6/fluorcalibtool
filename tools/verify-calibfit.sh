#!/usr/bin/env bash
# Offline calibration regression entrypoint. Does not download dependencies.
set -euo pipefail

usage() {
  cat <<'USAGE'
Usage: tools/verify-calibfit.sh [--with-qt] [--build-dir PATH]

Default: build and run the portable core and all 13 native fitting models.
         No Qt, Protobuf, Eigen, nanopb, vcpkg, or network is required.
--with-qt: additionally build and run standalone Qt/Protobuf regression tests.
           Requires Qt 5.15 and Protobuf already discoverable by CMake.
--build-dir: override the build directory (default: build/calibfit-local).

Tests intentionally use Debug so assert() remains active.
On Linux/macOS: bash tools/verify-calibfit.sh [--with-qt]
On Windows: use Git Bash with an available CMake/native C++ compiler, or
             run the three CMake commands printed in this script manually.
USAGE
}

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
with_qt=0
build_dir="${CALIBFIT_VERIFY_BUILD_DIR:-$root/build/calibfit-local}"
while (($#)); do
  case "$1" in
    --with-qt) with_qt=1; shift ;;
    --build-dir)
      if (($# < 2)); then echo 'Missing value for --build-dir' >&2; exit 2; fi
      build_dir="$2"; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

for exe in cmake ctest; do
  if ! command -v "$exe" >/dev/null 2>&1; then
    echo "Missing required tool: $exe" >&2
    exit 2
  fi
done

run_suite() {
  local label="$1" source="$2" output="$3"
  echo "=== $label: configure Debug (asserts enabled) ==="
  cmake -S "$source" -B "$output" -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
  echo "=== $label: build ==="
  cmake --build "$output" --config Debug --parallel 2
  echo "=== $label: test ==="
  ctest --test-dir "$output" --build-config Debug --output-on-failure --timeout 90
}

run_suite 'Portable 13-model core' "$root/tests/portable" "$build_dir/portable"
if ((with_qt)); then
  run_suite 'Standalone Qt/Protobuf regression' "$root/tests/standalone" "$build_dir/qt-models"
fi

echo 'PASS: all requested local calibration suites completed.'
