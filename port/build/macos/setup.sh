#!/usr/bin/env bash
# port/build/macos/setup.sh [--arm64-metal] DISC_DIR: one-time asset preparation (builds the tools with Xcode's clang).
#   unpacks default.xex -> default.pe, then translates the Xenos shaders into the MoltenVK shader pack, with rectangle lists as tessellation modules (MoltenVK has no geometry shaders).
#   --arm64-metal prepares the separate ABI 5 pack and Metal source archive.
#   Set HALO3_DLC to include extracted DLC maps in that shader pack.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../.." && pwd)
native_metal=0
if [ "${1:-}" = --arm64-metal ]; then
  native_metal=1
  shift
  export HALO3_GAME=${HALO3_GAME:-$repo/build-pc/macos/halo3-arm64-metal}
  [ -f "$HALO3_GAME" ] || { echo "setup.sh: run build.sh --arm64-metal first" >&2; exit 1; }
fi
disc=${1:?usage: setup.sh [--arm64-metal] DISC_DIR}
data="${HALO3_DATA:-$HOME/Library/Application Support/halo3}"
tools=$repo/build-pc/macos/tools
mkdir -p "$tools" "$data/shaders"
for t in xex2pe shaderpack xiso; do
  bash "$repo/port/tools/build-tool.sh" --if-stale "$t" "$tools/$t"
done
"$tools/xex2pe" "$disc/default.xex" "$data/default.pe"
dlc_args=()
if [ -n "${HALO3_DLC:-}" ]; then dlc_args=(--dlc-dir "$HALO3_DLC"); fi
# Title Update 2 has three additional shaders in the game executable.
game=${HALO3_GAME:-$repo/build-pc/macos/halo3}
if [ ! -f "$game" ] && [ -z "${HALO3_GAME:-}" ]; then game="$repo/build-pc/macos/halo3-arm64"; fi
game_args=()
if [ -f "$game" ]; then game_args=(--game "$game"); fi
if [ "$native_metal" = 1 ]; then
  # Do not replace a working pair if shader translation fails partway through.
  stage=$(mktemp -d "$data/shaders/.metal.XXXXXX")
  trap 'rm -rf "$stage"' EXIT
  "$tools/shaderpack" --game "$game" --xenos --xenos-abi 5 --all --progress --maps-dir "$disc/maps" \
    --executable "$data/default.pe" ${dlc_args[@]+"${dlc_args[@]}"} --out "$stage/xenos.pack" -j 1
  bash "$here/build-metal.sh" "$repo/build-pc/macos/metal-tools"
  "$repo/build-pc/macos/metal-tools/metal-shaders" "$stage/xenos.pack" "$stage/xenos.msl.pack"
  mv -f "$stage/xenos.msl.pack" "$data/shaders/halo3_xenos.msl.pack"
  mv -f "$stage/xenos.pack" "$data/shaders/halo3_shaders_metal.pack"
  echo "setup: Metal shaders ready."
  exit 0
fi
# MoltenVK has no buffer device addresses on macOS 12.
abi=6
if [[ $(sw_vers -productVersion) == 12.* ]]; then abi=7; fi
"$tools/shaderpack" ${game_args[@]+"${game_args[@]}"} --xenos --xenos-abi "$abi" --rect-tess --all --progress --maps-dir "$disc/maps" --executable "$data/default.pe" \
  ${dlc_args[@]+"${dlc_args[@]}"} --out "$data/shaders/halo3_shaders_macos.pack" -j "$(sysctl -n hw.ncpu)"
mkdir -p "$repo/build-pc/macos/lib"
echo "setup: done. Put a universal or matching-architecture libMoltenVK.dylib in build-pc/macos/lib."
