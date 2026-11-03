#!/usr/bin/env bash
# Bit-for-bit comparison of calibration results against the pre-refactor commit.
# Differences must match a rule listed in tests/differential/allowed-rules.txt.
set -euo pipefail

usage() {
  cat <<'USAGE'
Usage: tools/calib-diff.sh [--db PATH] [--tree PATH] [--baseline REV]

--db PATH        also refit the records of a project database (opened read-only)
--tree PATH      compare this source tree instead of ./src
--baseline REV   commit to compare against (default: 8127d83)
USAGE
}

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
baseline_rev=8127d83
database=""
tree="$root/src"
while (($#)); do
  case "$1" in
    --db) database="$2"; shift 2 ;;
    --tree) tree="$2"; shift 2 ;;
    --baseline) baseline_rev="$2"; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

prefix="${CALIB_PROTOBUF_PREFIX:-$root/build/linux-debug/vcpkg_installed/x64-linux-dynamic}"
if [[ ! -x "$prefix/tools/protobuf/protoc" ]]; then
  echo "protoc not found under $prefix; set CALIB_PROTOBUF_PREFIX" >&2
  exit 2
fi
export LD_LIBRARY_PATH="$prefix/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

work="$root/build/calib-diff"
harness="$root/tests/differential/CalibFingerprint.cpp"
flags=(-std=c++17 -O2 -ffp-contract=off -w)

# Baseline and working tree must use the same compiler, flags and protobuf.
build_tree() {
  local src="$2"
  local out="$work/$1"
  rm -rf "$out"
  mkdir -p "$out/gen" "$out/obj"
  "$prefix/tools/protobuf/protoc" -I "$src/database/calibfit/proto" \
    --cpp_out="$out/gen" "$src/database/calibfit/proto/fitting.proto"

  local header='"database/calibfit/iface/ModelAdapters.hpp"'
  if [[ -f "$src/database/calibfit/iface/PcModelAdapter.hpp" ]]; then
    header='"database/calibfit/iface/PcModelAdapter.hpp"'
  fi

  local sources=("$harness" "$out/gen/fitting.pb.cc")
  while IFS= read -r file; do sources+=("$file"); done < <(
    find "$src/database/calibfit" -name '*.cpp' \
      -not -path '*/fluor/*' -not -name 'CurveFitting.cpp' -not -name '*Nanopb*' \
      -not -name 'McuModelAdapter.cpp' | sort)

  local index=0 objects=() pids=()
  for file in "${sources[@]}"; do
    local object="$out/obj/$((index++)).o"
    objects+=("$object")
    g++ "${flags[@]}" -DCALIB_ADAPTER_HEADER="$header" -I"$src" -I"$out/gen" \
      -I"$prefix/include" -c "$file" -o "$object" &
    pids+=("$!")
  done
  local pid
  for pid in "${pids[@]}"; do wait "$pid"; done
  g++ "${objects[@]}" -L"$prefix/lib" -lprotobuf -lpthread -o "$out/fingerprint"
}

mkdir -p "$work"
case_file=""
if [[ -n "$database" ]]; then
  case_file="$work/database-cases.txt"
  python3 -I "$root/tests/differential/export_db.py" "$database" "$case_file"
fi

stamp="$baseline_rev $(sha256sum "$harness" | cut -d' ' -f1) $(g++ -dumpfullversion)"
if [[ ! -x "$work/baseline/fingerprint" || "$(cat "$work/baseline.stamp" 2>/dev/null)" != "$stamp" ]]; then
  echo "=== Building baseline $baseline_rev ==="
  rm -rf "$work/baseline-src"
  mkdir -p "$work/baseline-src"
  git -C "$root" archive "$baseline_rev" src/database/calibfit | tar -x -C "$work/baseline-src"
  build_tree baseline "$work/baseline-src/src"
  echo "$stamp" > "$work/baseline.stamp"
fi

echo "=== Building working tree ==="
build_tree current "$tree"

echo "=== Running fingerprints ==="
"$work/baseline/fingerprint" ${case_file:+"$case_file"} > "$work/baseline.txt"
"$work/current/fingerprint" ${case_file:+"$case_file"} > "$work/current.txt"

python3 -I "$root/tests/differential/compare.py" \
  --rules "$root/tests/differential/allowed-rules.txt" \
  "$work/baseline.txt" "$work/current.txt"
