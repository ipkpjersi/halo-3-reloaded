#!/usr/bin/env bash
# Build the standalone converter against the same SPIRV-Cross revision as
# summers-aaron/halo-3 v0.14.1. No Homebrew or runtime shader tools required.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?usage: build-metal.sh OUTPUT_DIR}
minimum=$(plutil -extract LSMinimumSystemVersion raw "$here/Info.plist")
revision=9386697ee5848b5244ebd39009568822a9d915bb
sha=092a12319ae7d8d37ed9e98664e14d86e76ca7dcbe511e9deac8f59bb8ef8614
mkdir -p "$out"
stage=$(mktemp -d "$out/.metal-build.XXXXXX")
trap 'rm -r -- "$stage"' EXIT
archive="$out/SPIRV-Cross-$revision.tar.gz"
if [[ ! -f $archive ]]; then
    curl --fail --silent --show-error --location --proto '=https' --proto-redir '=https' --retry 2 \
        "https://codeload.github.com/KhronosGroup/SPIRV-Cross/tar.gz/$revision" -o "$stage/source.tar.gz"
    mv "$stage/source.tar.gz" "$archive"
fi
if [[ $(shasum -a 256 < "$archive" | awk '{print $1}') != "$sha" ]]; then
    echo "Unexpected SPIRV-Cross archive. Remove $archive and try again." >&2
    exit 1
fi
tar -xzf "$archive" -C "$stage"
src="$stage/SPIRV-Cross-$revision"
clang++ -std=c++17 -O2 -arch arm64 -mmacosx-version-min="$minimum" -I"$src" \
    "$here/../../tools/metal/metal_shaders.cpp" \
    "$src"/spirv_{cross,cross_parsed_ir,parser,cfg,glsl,msl}.cpp \
    -lz -o "$stage/metal-shaders"
cp "$src/LICENSE" "$out/SPIRV-Cross.txt"
mv "$stage/metal-shaders" "$out/metal-shaders"
