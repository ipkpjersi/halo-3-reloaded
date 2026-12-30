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

printf '{ global: ANativeActivity_onCreate; Java_io_github_madebyjordan_halo3reloaded_TouchControls_*; local: *; };\n' > "$out/exports.ver"
"$compiler" --target="$target" --sysroot="$sysroot" -shared -static-libstdc++ \
  -o "$build/libhalo3.so" @"$out/objects.rsp" -landroid -llog -laaudio -lz -lm -ldl \
  -Wl,--allow-multiple-definition,--no-undefined,--no-dependent-libraries,-soname,libhalo3.so \
  -Wl,-z,max-page-size=16384,--build-id=sha1,--version-script="$out/exports.ver"

# Reject an oversized image before packaging. Include the zero-filled storage
# at the end of the library, which does not count towards its file size.
read -r base end < <(llvm-nm --defined-only "$build/libhalo3.so" | awk '
  $3 == "__ehdr_start" { base = $1 }
  $3 == "_end" { end = $1 }
  END { print base, end }')
if [[ -z $base || -z $end ]] || (( 16#$end <= 16#$base || 16#$end - 16#$base > 0x10000000 )); then
  echo "libhalo3.so does not fit the 256 MiB Xbox image window (0x$base to 0x$end)" >&2
  exit 1
fi
