# Halo 3 Reloaded on Android

This experimental port targets ARM64 devices running Android 9 or later. It uses Vulkan 1.2 or newer, AAudio and an Android gamepad. Touch taps can select menu items. Gameplay needs a controller. A device must also support the shader features used by the selected pack. In particular, Xenos packs require shader clip distances.

The Android host, launcher and build tools are adapted from [Android work by Aaron Summers](https://github.com/summers-aaron/halo-3/tree/fd0106503afb9ebc39af7321254bc7f27a9335b3/port/packaging/android). Reloaded uses its own app ID, `io.github.madebyjordan.halo3reloaded`. It can be installed alongside the upstream app. The two apps keep separate data.

## Set up a device

1. Install the APK and open **Halo 3 Reloaded**. For a development build with USB debugging enabled, run `adb install -r build-pc/android/halo3-debug.apk`.
2. Choose **Disc image** for an uncompressed, locally readable Xbox 360 Halo 3 ISO, or **Disc folder** for the folder containing `default.xex` and `maps/`. The launcher copies game files to its app-specific storage. Leave it open until the import finishes. You can also import multiplayer maps from your ODST Disc 2 ISO.
3. Choose **Import Vulkan shaders** and select `halo3_shaders.pack` from the shaders folder of your own Reloaded desktop installation. Use a Vulkan pack produced by the matching Reloaded version. The Android launcher does not build or download shaders. DirectX and OpenGL packs are incompatible.
4. Connect a gamepad and choose **Play**. For trouble starting the game, check `adb logcat -s Halo3 AndroidRuntime` for the first renderer or file error.

The APK contains no disc data or game shader packs. Imported files live in the external app files directory. Settings, profiles, saves and caches use private app storage. Uninstalling the app removes its data. To retain data, install updates with the same app ID and signing key.

## Build an APK

Use a case-sensitive Linux checkout with Bash, CMake 3.24 or newer, Ninja, Git, zip, Python 3.8 or newer, JDK 17, LLVM 22 or newer, Android SDK platform 35, Build Tools 35.0.0 and NDK r28c. Make sure the LLVM tools are on PATH as `clang`, `llvm-nm` and `llvm-objcopy`. The host uses the NDK compiler. Game and SDK objects use a separate Clang with the Microsoft ARM64 ABI and ELF output. Configuration checks that combination.

From the repository root, set `ANDROID_HOME` and `JAVA_HOME` to the SDK and JDK installations. Then run

```bash
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/28.2.13676358"
cmake -S port/build -B build-pc/android -G Ninja \
  --toolchain "$PWD/port/build/toolchains/aarch64-linux-android.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DHALO3_ANDROID_GAME_CLANG="$(command -v clang)"
cmake --build build-pc/android --target halo3_apk -j 1
```

The `halo3` target links `libhalo3.so`. The `halo3_apk` target also compiles the launcher, aligns the uncompressed library for 16 KiB pages, signs with a local debug key and verifies `build-pc/android/halo3-debug.apk`. The APK build uses Git release tags and history. For a shallow checkout set `HALO3_VERSION` and a positive integer `HALO3_ANDROID_VERSION_CODE` explicitly.

For a signed release use the `halo3_release_apk` target with a dedicated keystore. Provide `HALO3_ANDROID_KEYSTORE`, `HALO3_ANDROID_KEY_ALIAS`, `HALO3_ANDROID_KEYSTORE_PASS` and `HALO3_ANDROID_KEY_PASS` through the build environment. Keep credentials outside the checkout. The output is `Halo3-Reloaded-Android-arm64.apk` and a SHA-256 sidecar.

## Check the ARM64 port

The game and SDK share floating-point conversion rules and static object address handling with the Apple Silicon port. Thanks to [John Bowling](https://github.com/johnbowling) for the [ARM64 fixes](https://github.com/madebyjordan/halo-3-reloaded/pull/18).

From the repository root, run the following with Clang and `llvm-objdump` on PATH. Set `HALO3_ANDROID_GAME_CLANG` to use a specific Clang binary. This checks the generated instructions, conversion edge cases and 32-bit address storage for textures, tags and Bink audio without a device.

```bash
python3 -I -B port/build/tests/test_arm64.py
```

## Check the installer

The JDK-only checks use synthetic inputs. From the repository root run

```bash
src=port/packaging/android/src/io/github/madebyjordan/halo3reloaded
mkdir -p build-pc/android-tests
javac --release 8 -d build-pc/android-tests "$src"/{DiscImport,Xdvdfs}.java \
  port/packaging/android/tests/ImportTest.java
java -cp build-pc/android-tests io.github.madebyjordan.halo3reloaded.ImportTest
```

## Verify on a device

Before distributing a build, test a fresh install and a signed upgrade on physical ARM64 hardware. Cover both 4 KiB and 16 KiB page sizes where possible. Use `adb shell getconf PAGE_SIZE` to check the device.

- Check disc import, shader selection, controller input, a map load, Home and resume, rotation and save persistence.
- Check the first HD menu text, then play two movies with sound, including pause and resume. These exercise static objects stored in 32-bit game fields.
- Open a campaign terminal and check scrolling in both directions. Compare the same saved film on Android and desktop for simulation drift.
- Try campaign co-op as both host and client. Check loading, a long render wait, the pause menu and returning from Home. Background suspension can still interrupt a session.
- In `adb logcat -s Halo3 AndroidRuntime DEBUG`, look for the game image size on startup. An overlapping mapping message means the device already uses a fixed Xbox memory range. For crashes, keep the matching unstripped `libhalo3.so` from the build directory to resolve game addresses.
