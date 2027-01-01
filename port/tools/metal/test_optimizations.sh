#!/bin/bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
port="$here/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
if [ "$#" -gt 0 ]; then modules=$(cd "$1" && pwd); fi
cd "$work"
for test in cache_file vertex_rewrite; do
  "${CXX:-clang++}" -std=c++17 -Wall -Wextra -Werror "$here/${test}_test.cpp" -o "$test"
  if [ "$test" = cache_file ]; then "./$test" scratch.bin; else "./$test"; fi
done
flags=(-std=c++17 -O1 -fno-exceptions -fno-rtti -fno-strict-aliasing -fthreadsafe-statics -fwrapv
  -mmacosx-version-min=13.0 -DHALO3_64BIT=1 -DHALO3_NATIVE_METAL=1 -DPORT_MACOS_ARM64=1 -include "$port/sdk/runtime/port_abi.h" -I"$port/../include" -I"$port/../third_party" -Wno-unguarded-availability-new)
"${CXX:-clang++}" "${flags[@]}" -fobjc-arc "$here/pass_load_test.mm" "$port"/sdk/d3d/metal_*.mm \
  "$port/sdk/d3d/gpu_backend.cpp" "$port/sdk/d3d/xenos_vertex.cpp" "$port/data/geometry_swap.cpp" \
  "$port/shaders/shader_pack.cpp" -framework Foundation -framework Metal -framework QuartzCore -framework AppKit \
  -lz -Wl,-dead_strip -Wl,-no_fixup_chains -Wl,-undefined,dynamic_lookup -o "$work/pass_load_test"
export HALO3_METAL_CACHE_DIR="$work/caches" HALO3_DATA="$work/data"
export HALO3_METAL_WARM_CACHE=0 HALO3_METAL_KEY_PREWARM=0 MTL_DEBUG_LAYER=1
for period in 2 0; do
  HALO3_METAL_PASS_TRACE=$period ./pass_load_test
done
if [ "$#" -gt 0 ]; then
  "${CXX:-clang++}" -std=c++20 -O2 -fobjc-arc -Wall -Wextra -mmacosx-version-min=15.0 -framework Foundation -framework Metal \
    "$here/vertex_fetch_test.mm" "$port/sdk/d3d/metal_vertex_fetch.mm" -o vertex_fetch_test
  ./vertex_fetch_test "$modules" 0 1
fi
