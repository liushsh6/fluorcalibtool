#!/usr/bin/env bash
# Firmware checks for the calibration core: the shared code without any wire
# format, the nanopb adapter, PC/firmware byte parity and a Cortex-M7 build.
# None of this needs Qt, and none of it is part of the application build.
set -euo pipefail

usage() {
  cat <<'USAGE'
Usage: tools/verify-calibfit.sh [--nanopb PATH]

--nanopb PATH   nanopb source tree (default: $NANOPB_ROOT, then the copy in the
                sibling firmware project ../fluor_h723/src/third_party/nanopb)

CALIB_PROTOBUF_PREFIX selects the protobuf install used for the PC side of the
byte comparison. Reports stack frames from the compiler; it cannot measure a
real thread high-water mark, heap use or timing on the device.
USAGE
}

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
nanopb_source="${NANOPB_ROOT:-$root/../fluor_h723/src/third_party/nanopb}"
while (($#)); do
  case "$1" in
    --nanopb) nanopb_source="$2"; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done
if [[ ! -f "$nanopb_source/pb.h" ]]; then
  echo "nanopb not found at $nanopb_source" >&2
  exit 2
fi

prefix="${CALIB_PROTOBUF_PREFIX:-$root/build/linux-debug/vcpkg_installed/x64-linux-dynamic}"
protoc_dir="$prefix/tools/protobuf"
if [[ -x "$protoc_dir/protoc" ]]; then
  export PATH="$protoc_dir:$PATH"
  export LD_LIBRARY_PATH="$prefix/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  protobuf_flags=(-I"$prefix/include" -L"$prefix/lib")
else
  protobuf_flags=()
fi

src="$root/src"
calibfit="$src/database/calibfit"
work="$root/build/calib-verify"
rm -rf "$work"
mkdir -p "$work"

portable=(
  "$calibfit/iface/CalibEngine.cpp"
  "$calibfit/iface/ModelFactory.cpp"
  "$calibfit/solvers/Dense.cpp"
  "$calibfit/solvers/LevenbergMarquardt.cpp"
  "$calibfit/solvers/Piecewise.cpp"
)
strict=(-std=c++11 -pedantic-errors -Wall -Wextra -fno-exceptions -fno-rtti -g)

echo "=== Portable core, no wire format ==="
g++ "${strict[@]}" -O1 -fsanitize=address,undefined -I"$src" \
  "$root/tests/portable/CalibPortableTest.cpp" "${portable[@]}" \
  -o "$work/portable"
"$work/portable"

echo "=== Generating nanopb messages ==="
# The generator writes next to itself, so it runs from a private copy.
nanopb="$work/nanopb"
cp -r "$nanopb_source" "$nanopb"
generated="$work/nanopb-generated"
mkdir -p "$generated"
(cd "$calibfit/proto" &&
  PYTHONDONTWRITEBYTECODE=1 python3 "$nanopb/generator/nanopb_generator.py" \
    -q -D "$generated" fitting.proto)

nanopb_c=("$nanopb/pb_common.c" "$nanopb/pb_decode.c" "$nanopb/pb_encode.c")
for file in "${nanopb_c[@]}" "$generated/fitting.pb.c"; do
  gcc -c -g -I"$nanopb" -I"$generated" "$file" \
    -o "$generated/$(basename "$file").o"
done
nanopb_objects=("$generated"/*.c.o)

echo "=== Firmware adapter on nanopb ==="
g++ "${strict[@]}" -O1 -fsanitize=address,undefined -I"$src" -I"$nanopb" \
  -isystem "$generated" "$root/tests/nanopb/McuCalibModelTest.cpp" \
  "$calibfit/iface/McuModelAdapter.cpp" "$calibfit/codec/ModelCodecNanopb.cpp" \
  "${portable[@]}" "${nanopb_objects[@]}" -o "$work/mcu"
"$work/mcu"

echo "=== PC and firmware encode the same bytes ==="
g++ "${strict[@]}" -I"$src" -I"$nanopb" -isystem "$generated" \
  "$root/tests/codec/CodecFingerprint.cpp" \
  "$calibfit/codec/ModelCodecNanopb.cpp" "${nanopb_objects[@]}" \
  -o "$work/codec-nanopb"
mkdir -p "$work/protobuf-generated"
(cd "$calibfit/proto" && protoc --cpp_out="$work/protobuf-generated" fitting.proto)
g++ -std=c++17 -w ${protobuf_flags[@]+"${protobuf_flags[@]}"} -I"$src" \
  -I"$work/protobuf-generated" "$root/tests/codec/CodecFingerprint.cpp" \
  "$calibfit/codec/ModelCodecProtobuf.cpp" \
  "$work/protobuf-generated/fitting.pb.cc" -lprotobuf -lpthread \
  -o "$work/codec-protobuf"
"$work/codec-nanopb" > "$work/codec-nanopb.txt"
"$work/codec-protobuf" > "$work/codec-protobuf.txt"
cmp "$work/codec-nanopb.txt" "$work/codec-protobuf.txt"
echo "PASS: $(wc -l < "$work/codec-nanopb.txt") encoded messages match"

echo "=== Cortex-M7 build ==="
arm="$work/arm"
mkdir -p "$arm"
arm_flags=(-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -Os
           -ffunction-sections -fdata-sections -fstack-usage)
for file in "${portable[@]}" "$calibfit/iface/McuModelAdapter.cpp" \
    "$calibfit/codec/ModelCodecNanopb.cpp"; do
  arm-none-eabi-g++ -std=c++11 -pedantic-errors -fno-exceptions -fno-rtti \
    "${arm_flags[@]}" -I"$src" -I"$nanopb" -isystem "$generated" \
    -c "$file" -o "$arm/$(basename "$file").o"
done
arm-none-eabi-size "$arm"/*.o
if arm-none-eabi-nm -C -u "$arm"/*.o |
    grep -E 'operator new|operator delete|malloc|calloc|free$|__cxa_throw|__cxa_guard|printf|Q[A-Z][a-z]+|google::protobuf'; then
  echo "The firmware objects use heap, exceptions, stdio, Qt or protobuf" >&2
  exit 1
fi
python3 -I "$root/tests/nanopb/check_stack.py" "$arm"

echo "PASS: all calibration firmware checks"
