#!/usr/bin/env bash
# Build a single arm64 APK using only the JDK and Android SDK build tools.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
release=${HALO3_ANDROID_RELEASE:-0}
if [[ ${1:-} == --release ]]; then release=1; shift; fi
if [[ $# != 3 || ! $release =~ ^[01]$ ]]; then
  echo "Usage: $0 [--release] BUILD_DIR MIN_API LLVM_STRIP (HALO3_ANDROID_RELEASE=0 or 1)" >&2
  exit 2
fi
build=$(cd "$1" && pwd)
export TMPDIR="$build/apk/temp"
mkdir -p "$TMPDIR"
minimum_api=$2
strip=$3
sdk=${ANDROID_HOME:?Set ANDROID_HOME to your Android SDK}
jdk=${JAVA_HOME:?Set JAVA_HOME to a JDK}
export PATH="$jdk/bin:$PATH"
tools=$sdk/build-tools/${HALO3_ANDROID_BUILD_TOOLS:-35.0.0}
target_api=${HALO3_ANDROID_TARGET_API:-35}
platform=$sdk/platforms/android-$target_api/android.jar
out=$build/apk
mkdir -p "$out"
stage=$(mktemp -d "$out/package.XXXXXXXX")
trap 'find "$stage" -depth -delete' EXIT
mkdir -p "$stage"/{classes,dex,lib/arm64-v8a}
version=${HALO3_VERSION:-}
if [[ -z $version && -s $root/VERSION ]]; then version=$(tr -d '\r\n' < "$root/VERSION"); fi
if [[ -z $version ]]; then
  version=$(git -C "$root" describe --tags --match 'v[0-9]*.[0-9]*.[0-9]*') ||
    { echo "Set HALO3_VERSION or provide a VERSION file or a reachable release tag." >&2; exit 1; }
fi
if [[ ! $version =~ ^v?[0-9]+\.[0-9]+\.[0-9]+(\.[0-9]+)?(-(alpha|beta|rc)(\.[0-9]+)*)?(-[0-9]+-g[0-9a-fA-F]+)?$ ]]; then
  echo "Invalid Android release version: $version (expected vMAJOR.MINOR.PATCH[.HOTFIX][-(alpha|beta|rc).N] or git describe)" >&2
  exit 1
fi
code=${HALO3_ANDROID_VERSION_CODE:-}
if [[ -z $code ]]; then
  if [[ $(git -C "$root" rev-parse --is-shallow-repository 2>/dev/null) != false ]]; then
    echo "Set HALO3_ANDROID_VERSION_CODE or build with full Git history." >&2
    exit 1
  fi
  code=$(git -C "$root" rev-list --count HEAD)
fi
if [[ ! $code =~ ^[1-9][0-9]{0,9}$ ]] || (( code > 2100000000 )); then
  echo "Android version code must be an integer from 1 to 2100000000." >&2
  exit 1
fi
debug=()
if (( release )); then
  apk=Halo3-Reloaded-Android-arm64.apk
  for var in HALO3_ANDROID_KEYSTORE HALO3_ANDROID_KEYSTORE_PASS HALO3_ANDROID_KEY_ALIAS HALO3_ANDROID_KEY_PASS; do
    if [[ -z ${!var:-} ]]; then echo "Release signing requires $var." >&2; exit 1; fi
  done
  if [[ $HALO3_ANDROID_KEYSTORE -ef $out/debug.keystore || $HALO3_ANDROID_KEY_ALIAS == androiddebugkey ]]; then
    echo "Release signing requires a dedicated release key." >&2
    exit 1
  fi
  signing=(--ks "$HALO3_ANDROID_KEYSTORE" --ks-key-alias "$HALO3_ANDROID_KEY_ALIAS"
           --ks-pass env:HALO3_ANDROID_KEYSTORE_PASS --key-pass env:HALO3_ANDROID_KEY_PASS)
else
  apk=halo3-debug.apk
  key=$out/debug.keystore
  debug+=(--debug-mode)
  if [[ ! -f $key ]]; then
    "$jdk/bin/keytool" -genkeypair -keystore "$key" -storepass android -keypass android \
      -alias androiddebugkey -dname "CN=Android Debug" -keyalg RSA -keysize 2048 -validity 10000
  fi
  signing=(--ks "$key" --ks-pass pass:android --ks-key-alias androiddebugkey)
fi

"$tools/aapt2" compile --dir "$here/res" -o "$stage/resources.zip"
"$tools/aapt2" link --manifest "$here/AndroidManifest.xml" --java "$stage/generated" \
  "${debug[@]}" --version-name "$version" --version-code "$code" --min-sdk-version "$minimum_api" \
  --target-sdk-version "$target_api" -I "$platform" \
  -o "$stage/unsigned.apk" "$stage/resources.zip"
# Offline builds may point HALO3_ZXING_JAR at a pre-fetched copy.
zxing=${HALO3_ZXING_JAR:-"$out/zxing-core-3.5.3.jar"}
if [[ ! -f "$zxing" && -z ${HALO3_ZXING_JAR:-} ]]; then
  curl -fsSL https://repo.maven.apache.org/maven2/com/google/zxing/core/3.5.3/core-3.5.3.jar -o "$stage/core.jar"
  mv "$stage/core.jar" "$zxing"
fi
echo "8d8064c1636fdaef7189dd9055c7d59950a8940a12f2293956446ec3c109fd82  $zxing" | shasum -a 256 -c -
sources=("$here"/src/io/github/madebyjordan/halo3reloaded/*.java "$stage"/generated/io/github/madebyjordan/halo3reloaded/R.java)
"$jdk/bin/javac" -J-Djava.io.tmpdir="$TMPDIR" --release 8 -encoding UTF-8 -Xlint:all -Werror \
  -classpath "$platform:$zxing" -d "$stage/classes" "${sources[@]}"
"$jdk/bin/jar" -J-Djava.io.tmpdir="$TMPDIR" cf "$stage/classes.jar" -C "$stage/classes" .
"$tools/d8" -JDjava.io.tmpdir="$TMPDIR" --release --lib "$platform" --min-api "$minimum_api" \
  --output "$stage/dex" "$stage/classes.jar" "$zxing"
for binary in libhalo3.so libshaderpack.so; do
  "$strip" --strip-unneeded -o "$stage/lib/arm64-v8a/$binary" "$build/$binary"
done
(cd "$stage/dex" && zip -q ../unsigned.apk classes.dex)
(cd "$stage" && zip -q -0 unsigned.apk lib/arm64-v8a/libhalo3.so lib/arm64-v8a/libshaderpack.so)
"$tools/zipalign" -f -P 16 4 "$stage/unsigned.apk" "$stage/aligned.apk"
"$tools/apksigner" sign "${signing[@]}" --v4-signing-enabled false --out "$stage/signed.apk" "$stage/aligned.apk"
"$tools/apksigner" verify "$stage/signed.apk"
"$tools/zipalign" -c -P 16 4 "$stage/signed.apk"
debuggable=true
if (( release )); then debuggable=false; fi
"$tools/aapt2" dump xmltree --file AndroidManifest.xml "$stage/signed.apk" > "$stage/manifest.txt"
grep -Eq "android:debuggable\([^)]*\)=$debuggable$" "$stage/manifest.txt"
mv "$stage/signed.apk" "$stage/$apk"
if (( release )); then
  (cd "$stage" && sha256sum "$apk" > "$apk.sha256")
fi
rm -f "$build/$apk.idsig"
mv -f "$stage/$apk" "$build/$apk"
if (( release )); then mv -f "$stage/$apk.sha256" "$build/$apk.sha256"; fi
echo "$build/$apk"
