#!/usr/bin/env bash
# Link the standalone game into the library loaded by NativeActivity.
set -euo pipefail
build=$1 compiler=$2 target=$3 sysroot=$4
port=$(cd "$(dirname "$0")/../.." && pwd)
out=$build/android-link
mkdir -p "$out"
# Preserve CMake's object order, including the game's intentional duplicate definitions.
# MS names need escaping for ELF. Only game/SDK calls use the MS libc bridge.
awk -v game="$build/CMakeFiles/halo3_game.dir/" '
  FNR == NR { if ($0 !~ /^#/ && NF) units["/" $1] = 1; next }
  index($0, game) == 1 {
    unit = $0; sub(/\.(o|obj)$/, "", unit)
    for (u in units) if (substr(unit, length(unit) - length(u) + 1) == u) next
  }
  NF { print }' "$port/build/sdk-replaced-units.txt" "$build/android-objects.txt" > "$out/selected.txt"

while IFS= read -r object; do
  case $object in
    "$build"/CMakeFiles/halo3_game.dir/*|"$build"/CMakeFiles/halo3_sdk.dir/*)
      renamed=$out/elf/${object#"$build"/CMakeFiles/}
      bash "$port/build/elf-names.sh" "$object" "$renamed" "$port/sdk/runtime/ms_libc_linux64.map"
      object=$renamed ;;
  esac
  printf '"%s"\n' "$object"
done < "$out/selected.txt" > "$out/objects.rsp"

printf '{ global: ANativeActivity_onCreate; local: *; };\n' > "$out/exports.ver"
"$compiler" --target="$target" --sysroot="$sysroot" -shared -static-libstdc++ \
  -o "$build/libhalo3.so" @"$out/objects.rsp" -landroid -llog -laaudio -lz -lm -ldl \
  -Wl,--allow-multiple-definition,--no-undefined,--no-dependent-libraries,-soname,libhalo3.so \
  -Wl,-z,max-page-size=16384,--build-id=sha1,--version-script="$out/exports.ver"
