#!/usr/bin/env bash
# Firmware checks for the calibration core and V2 package: nanopb generation,
# PC/firmware byte parity, frame interoperability and Cortex-M7 resource reports.
# None of this needs Qt, and none of it is part of the application build.
set -euo pipefail

usage() {
  cat <<'USAGE'
Usage: tools/verify-calibfit.sh [--nanopb PATH]

--nanopb PATH   nanopb source tree (default: $NANOPB_ROOT, then the copy in the
                sibling firmware project ../fluor_h723/src/third_party/nanopb)

CALIB_PROTOBUF_PREFIX selects the protobuf install used for the PC side of the
byte comparison. MINIZ_ROOT selects miniz sources (default: next to nanopb);
miniz_export.h must already be generated there by miniz's CMake configuration.
Reports stack frames from the compiler; it cannot measure a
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

python3 "$root/tools/generate-item-limits.py" --check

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
    -q -D "$generated" fitting.proto item.proto package.proto signal.proto)

# Large ItemPackage arrays require 32-bit nanopb descriptors. This is an ABI
# setting, not a wire-format change: every translation unit including pb.h
# (runtime, generated descriptors and C++ users) must agree.
nanopb_flags=(-DPB_FIELD_32BIT)
nanopb_c=("$nanopb/pb_common.c" "$nanopb/pb_decode.c" "$nanopb/pb_encode.c")
for file in "${nanopb_c[@]}" "$generated"/*.pb.c; do
  gcc -c -g "${nanopb_flags[@]}" -I"$nanopb" -I"$generated" "$file" \
    -o "$generated/$(basename "$file").o"
done
nanopb_objects=("$generated"/*.c.o)
g++ "${strict[@]}" "${nanopb_flags[@]}" -I"$src" -I"$nanopb" -isystem "$generated"   "$root/tests/nanopb/ItemLimitsCheck.cpp" -o "$work/item-limits"
"$work/item-limits"

echo "=== Firmware adapter on nanopb ==="
g++ "${strict[@]}" "${nanopb_flags[@]}" -O1 -fsanitize=address,undefined -I"$src" -I"$nanopb" \
  -isystem "$generated" "$root/tests/nanopb/McuCalibModelTest.cpp" \
  "$calibfit/iface/McuModelAdapter.cpp" "$calibfit/codec/ModelCodecNanopb.cpp" \
  "${portable[@]}" "${nanopb_objects[@]}" -o "$work/mcu"
"$work/mcu"

echo "=== PC and firmware encode the same bytes ==="
g++ "${strict[@]}" "${nanopb_flags[@]}" -I"$src" -I"$nanopb" -isystem "$generated" \
  "$root/tests/codec/CodecFingerprint.cpp" \
  "$calibfit/codec/ModelCodecNanopb.cpp" "${nanopb_objects[@]}" \
  -o "$work/codec-nanopb"
mkdir -p "$work/protobuf-generated"
(cd "$calibfit/proto" && protoc --cpp_out="$work/protobuf-generated" fitting.proto item.proto package.proto signal.proto)
g++ -std=c++17 -w ${protobuf_flags[@]+"${protobuf_flags[@]}"} -I"$src" \
  -I"$work/protobuf-generated" "$root/tests/codec/CodecFingerprint.cpp" \
  "$calibfit/codec/ModelCodecProtobuf.cpp" \
  "$work/protobuf-generated/fitting.pb.cc" -lprotobuf -lpthread \
  -o "$work/codec-protobuf"
"$work/codec-nanopb" > "$work/codec-nanopb.txt"
"$work/codec-protobuf" > "$work/codec-protobuf.txt"
cmp "$work/codec-nanopb.txt" "$work/codec-protobuf.txt"
echo "PASS: $(wc -l < "$work/codec-nanopb.txt") encoded messages match"

echo "=== Complete ItemPackage protobuf/nanopb interoperability ==="
miniz_source="${MINIZ_ROOT:-$(dirname "$nanopb_source")/miniz}"
if [[ ! -f "$miniz_source/miniz.c" ]]; then
  echo "miniz not found at $miniz_source (set MINIZ_ROOT)" >&2
  exit 2
fi
miniz_objects=()
for file in miniz.c miniz_tdef.c miniz_tinfl.c; do
  gcc -c -O1 -DMINIZ_NO_ARCHIVE_APIS -I"$miniz_source" "$miniz_source/$file" -o "$work/$file.o"
  miniz_objects+=("$work/$file.o")
done
gcc -c -I"$src/public/utils/base45" "$src/public/utils/base45/base45.c" -o "$work/base45.o"
g++ "${strict[@]}" "${nanopb_flags[@]}" -O1 -I"$src" -I"$nanopb" -I"$miniz_source" -I"$src/public/utils/base45" -isystem "$generated" \
  "$root/tests/codec/PackageInterop.cpp" "${nanopb_objects[@]}" "${miniz_objects[@]}" "$work/base45.o" -o "$work/package-nanopb"
g++ -std=c++17 -O1 -w ${protobuf_flags[@]+"${protobuf_flags[@]}"} -I"$src" -I"$src/public/utils/base45" -I"$work/protobuf-generated" \
  "$root/tests/codec/PackageInterop.cpp" "$work/protobuf-generated/fitting.pb.cc" \
  "$work/protobuf-generated/item.pb.cc" "$work/protobuf-generated/package.pb.cc" "$work/base45.o" \
  -lprotobuf -lpthread -lz -o "$work/package-protobuf"
"$work/package-nanopb" emit "$work/nanopb-package-"
"$work/package-protobuf" emit "$work/protobuf-package-"
for variant in 0 1; do cmp "$work/nanopb-package-$variant.raw" "$work/protobuf-package-$variant.raw"; done
"$work/package-nanopb" check "$work/protobuf-package-"
"$work/package-protobuf" check "$work/nanopb-package-"
echo "PASS: full messages match, zlib/miniz QR and card frames decode in both directions"

echo "=== Cortex-M7 build ==="
arm="$work/arm"
mkdir -p "$arm"
arm_flags=(-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -Os
           -ffunction-sections -fdata-sections -fstack-usage)
for file in "${portable[@]}" "$calibfit/iface/McuModelAdapter.cpp" \
    "$calibfit/codec/ModelCodecNanopb.cpp"; do
  arm-none-eabi-g++ -std=c++11 -pedantic-errors -fno-exceptions -fno-rtti \
    "${arm_flags[@]}" "${nanopb_flags[@]}" -I"$src" -I"$nanopb" -isystem "$generated" \
    -c "$file" -o "$arm/$(basename "$file").o"
done
arm-none-eabi-size "$arm"/*.o
if arm-none-eabi-nm -C -u "$arm"/*.o |
    grep -E 'operator new|operator delete|malloc|calloc|free$|__cxa_throw|__cxa_guard|printf|Q[A-Z][a-z]+|google::protobuf'; then
  echo "The firmware objects use heap, exceptions, stdio, Qt or protobuf" >&2
  exit 1
fi
python3 -I "$root/tests/nanopb/check_stack.py" "$arm"

echo "=== Complete package Cortex-M7 resource report (separate from core no-heap gate) ==="
package_arm="$work/arm-package"
mkdir -p "$package_arm"
arm-none-eabi-g++ -std=c++11 -pedantic-errors -fno-exceptions -fno-rtti "${arm_flags[@]}" "${nanopb_flags[@]}" \
  -I"$src" -I"$nanopb" -isystem "$miniz_source" -I"$src/public/utils/base45" -isystem "$generated" \
  -c "$root/tests/nanopb/PackageResourceProbe.cpp" -o "$package_arm/package.o"
for file in "${nanopb_c[@]}" "$generated"/*.pb.c; do
  arm-none-eabi-gcc "${arm_flags[@]}" "${nanopb_flags[@]}" \
    -I"$nanopb" -I"$generated" -c "$file" \
    -o "$package_arm/$(basename "$file").o"
done
for file in miniz.c miniz_tdef.c miniz_tinfl.c; do
  arm-none-eabi-gcc "${arm_flags[@]}" -DMINIZ_NO_ARCHIVE_APIS -I"$miniz_source" \
    -c "$miniz_source/$file" -o "$package_arm/$file.o"
done
arm-none-eabi-size "$package_arm"/*.o
python3 - "$package_arm" <<'PYRESOURCE'
import pathlib,sys
frames=[]
for file in pathlib.Path(sys.argv[1]).glob("*.su"):
    for line in file.read_text().splitlines():
        fields=line.split("\t")
        if len(fields)>=3 and fields[1].isdigit(): frames.append((int(fields[1]),fields[0]))
for size,name in sorted(frames,reverse=True)[:8]: print(f"{size:6d} B {name}")
print("Compiler frames only; caller buffers and device thread high-water mark are additional.")
PYRESOURCE
if arm-none-eabi-nm -C -u "$package_arm"/*.o | grep -E 'operator new|operator delete|malloc|calloc|realloc|free$'; then
  echo "NOTE: complete miniz package backend uses heap; the portable calibration no-heap gate does not apply to it."
fi

echo "PASS: all calibration firmware checks"
