# Halo 3 Reloaded — Android Preview

Android Preview targets ARM64 devices running Android 9 or later. It uses Vulkan 1.1 or newer and AAudio. You can play with the touchscreen or an Android gamepad. A device must also support the shader features used by the selected pack. In particular, Xenos packs require shader clip distances.

The Android host, launcher and build tools are adapted from [Android work by Aaron Summers](https://github.com/summers-aaron/halo-3/tree/fd0106503afb9ebc39af7321254bc7f27a9335b3/port/packaging/android). Reloaded uses its own app ID, `io.github.madebyjordan.halo3reloaded`. It can be installed alongside the upstream app. The two apps keep separate data.

## Set up a device

1. Install the APK and open **Halo 3 Reloaded**. For a development build with USB debugging enabled, run `adb install -r build-pc/android/halo3-debug.apk`.
2. Choose **Install Halo 3**. The launcher checks for disc images in the game folder and the app’s external files folders, including their `Discs` subfolders. Select a detected image or choose **Choose ISO** or **Choose folder** for the folder containing `default.xex` and `maps/`. Leave the launcher open while it copies the game. Under **Manage game** you can add ODST Disc 2 maps the same way. The launcher distinguishes them from Halo 3 automatically. ODST Campaign Disc 1 is unsupported.
3. Keep the launcher open while it builds Vulkan shaders from the installed maps and the app's game library. This runs locally after a disc or ODST map import. The launcher also builds a missing pack on first opening an existing installation. It reuses the completed pack on later launches.
4. When the launcher says **Ready to play**, choose **Play**. Vulkan prepares common graphics pipelines in the background during the intro and menus. You can start a match immediately. Work continues during play, prioritising the loading map. The first use of an uncached effect can still hitch. For trouble starting the game, check `adb logcat -s Halo3 AndroidRuntime` for the first renderer or file error.

**Build shaders** retries an interrupted build. **Rebuild shaders** replaces an existing pack, for example after a driver update or if an old desktop pack fails. You can cancel a build. The launcher checks the new pack before replacing the previous file. After a map import, Play waits for an updated pack. **Import pack** remains available for a compatible Vulkan pack from your own matching Reloaded installation.

The APK contains no disc data or game shader packs. Install updates over the existing app with the same app ID and signing key. **Uninstalling or clearing app data can erase the install and saves, including on an SD card.**

## Bring a profile from your PC

On your computer, select your named profile and choose **Menu → Profiles → QR / code**. On Android, tap **Link profile** and scan the QR on your computer. If you can’t scan it, tap **Enter code instead**, type the six characters shown alongside the QR and tap **Connect**. Devices without a rear camera go straight to code entry. Approve on your computer only when the profile and number match on both screens. Codes expire after five minutes.

The scanner uses ZXing Core locally. Your phone creates its own sign-in and keeps it in private app storage. Tap the profile name to add another profile, switch, sync now or use local Player 1. Pair each named profile separately.

The launcher syncs when opened, before play and on return from the game. It combines completed missions and skulls and uses the PC’s appearance and controls on first link. Later changes use the more recent settings. If you play offline, reopen the launcher online to sync before switching devices. The dashboard can display linked gamerscore. Mid-mission checkpoints, Forge files and native achievement records stay local.

## Choose where to keep data

Open **Data locations** before importing or any time the game is closed. Existing installations keep their original folders until you choose another location. Select either category, pick a drive, enter a new folder name and tap **Use folder**. Repeat for the other category if needed.

- **Game files and shaders** includes the imported disc, additional maps, shader pack and the game’s `halo3.ini`. It defaults to the app’s primary external files directory. New folders use `Reloaded/Games/<name>`.
- **Player saves and profiles** includes profiles, saved content, Forge files and the two utility partitions that hold preferences, autosaves and films. It defaults to private app storage. New folders use `Reloaded/Saves/<name>`. Account credentials and console identity stay in private storage.

The launcher lists writable app storage on the device and mounted secondary volumes that Android exposes to the app. App-private storage and Device storage often share the same physical space. The game needs native paths for memory mapping, seeking and atomic file replacement. The system document picker still works for imports. Save locations are limited to these app folders. No broad file access permission is required.

Allow enough free space on the destination for a full copy, even when switching folders on the same drive. Keep the launcher open and the drive connected. The launcher verifies each file before switching and removing the originals. **Cancel move** keeps the previous location. Existing folders are never merged. If a selected drive is missing, reconnect it and choose **Data locations → Refresh**. Play stays disabled until both locations are available.

## How the launcher builds shaders

The signed APK includes an ARM64 build of Reloaded’s shaderpack tool. The Android package manager installs its executable alongside `libhalo3.so`. The launcher runs it in a separate process with one worker, memory-mapped maps and no external optimizer. Android chooses the layout from the Vulkan loader, driver features and descriptor limits. It uses ABI 6 for bindless devices, ABI 5 for other devices with buffer addresses and ABI 7 for Vulkan 1.1 or devices without buffer addresses. It selects tessellation for rectangle lists on devices with tessellation and no geometry shaders.

## Android Vulkan 1.1

The Android renderer selects its path from the Vulkan loader and GPU versions. On 1.1 it uses render passes with ordinary framebuffers, storage buffers for vertex data and the original Vulkan barriers. It converts ABI 7 shaders and built-in modules to SPIR-V 1.3 as it loads them. No GPU brand check or alternate driver is needed.

The launcher automatically generates ABI 7 with `--no-opt` for Vulkan 1.1. ABI 5 and 6 packs require newer driver features. To build an optional replacement on a computer, use the matching Reloaded shaderpack tool, game binary and your own extracted maps. Pick a new output file to preserve your desktop shaders.

From the Windows installation folder, run this in PowerShell after changing the example maps path.

```powershell
.\bin\shaderpack.exe --xenos --xenos-abi 7 --no-opt --all --maps-dir "D:\Halo3\maps" --game ".\bin\halo3.exe" --out ".\halo3_android_abi7.pack" -j 1
```

On macOS or Linux, use the same flags with the native tool and the matching game binary. For a GPU with tessellation and no geometry shaders, add `--rect-tess` so rectangle lists render. Include any additional local DLC with `--dlc-dir`. Copy only your resulting pack to your device. Choose **Import pack** and check that the launcher shows **ABI 7**.

Vulkan 1.1 alone does not guarantee compatibility. The GPU needs presentation, a graphics and compute queue, shader clip distances, dynamic indexing of storage buffer arrays and enough descriptors. The ABI 7 layout uses three sets, 20 storage buffers, 192 samplers, 128 sampled images and six dynamic uniform buffers. Look for the selected renderer or the first unsupported feature in `adb logcat -s Halo3`.

To exercise the fallback on a newer Android device, run `adb shell setprop debug.halo3.vulkan_max 1.1` before choosing **Rebuild shaders**. Confirm ABI 7 and launch a fresh game process. The log should report `Vulkan 1.1 device: render passes (bound views)`. Use `1.2` to exercise 1.2 or `0` to return to automatic negotiation. A capped run tests the code path and cannot reproduce all behavior of older mobile drivers.

## Touch controls

With no gamepad connected, tap menu items directly or use **A** to select and **B** to go back. Tap **Pad** to show all the controls in a menu. The full pad appears automatically during gameplay. Connecting a gamepad for player one hides the touch controls. Disconnecting it brings them back.

- Drag **L** to move and **R** to look. Hold **RT** to fire and drag it to aim while firing. If you hold **R** too, it takes priority for aiming.
- Tap **LS** or **RS** to click a stick. **Menu** opens the pause menu. The buttons follow your selected controller layout. Touch uses the same player-one input and aim assist as a gamepad.
- In a menu, tap **Touch** to change button opacity and look sensitivity. On devices with a gyroscope you can enable motion aiming and tune its sensitivity. It starts off.
- Choose **Touch → Edit layout**, drag the controls, then tap **Save layout**. Overlapping controls snap back. **Reset** previews the default layout. Save it to keep the change or tap **Cancel** to discard edits.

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

The `halo3` target links `libhalo3.so`. The `halo3_apk` target also compiles the launcher and `halo3_shaderpack`, aligns both native binaries for 16 KiB pages, signs with a local debug key and verifies `build-pc/android/halo3-debug.apk`. The APK build uses Git release tags and history. For a shallow checkout set `HALO3_VERSION` and a positive integer `HALO3_ANDROID_VERSION_CODE` explicitly.

For a signed release use the `halo3_release_apk` target with a dedicated keystore. Provide `HALO3_ANDROID_KEYSTORE`, `HALO3_ANDROID_KEY_ALIAS`, `HALO3_ANDROID_KEYSTORE_PASS` and `HALO3_ANDROID_KEY_PASS` through the build environment. Keep credentials outside the checkout. The output is `Halo3-Reloaded-Android-arm64.apk` and a SHA-256 sidecar.

## Check the ARM64 port

The game and SDK share floating-point conversion rules and static object address handling with the Apple Silicon port. Thanks to [John Bowling](https://github.com/johnbowling) for the [ARM64 fixes](https://github.com/madebyjordan/halo-3-reloaded/pull/18).

From the repository root, run the following with Clang and `llvm-objdump` on PATH. Set `HALO3_ANDROID_GAME_CLANG` to use a specific Clang binary. This checks the generated instructions, conversion edge cases and 32-bit address storage for textures, tags and Bink audio without a device.

```bash
python3 -I -B port/build/tests/test_arm64.py
```

To validate the Android shader conversion, put a C++17 compiler and `spirv-val` on PATH. Run `python3 port/packaging/android/tests/test_vulkan11.py` from the repository root. To check your own modules too, add `--xenos-modules DIR` when generating the pack and pass that directory to the test. Keep these modules outside the checkout.

To check tiled texture conversion against linear data, run the first test on an ARM64 host for NEON coverage. The second test checks 16-bit texture selection and colour channels with the emulator's Vulkan capabilities.

```bash
mkdir -p build-pc/android-tests
clang++ -std=c++17 -O2 -DHALO3_64BIT port/tools/tests/texture_tiling.cpp port/data/texture_convert.cpp -o build-pc/android-tests/texture_tiling
build-pc/android-tests/texture_tiling
clang++ -std=c++17 port/packaging/android/tests/Texture565Test.cpp -o build-pc/android-tests/texture565
build-pc/android-tests/texture565
```

## Check the installer, storage and touch controls

APK packaging fetches ZXing Core 3.5.3 once from Maven Central and checks its SHA-256 digest. For offline builds set `HALO3_ZXING_JAR` to that JAR. Its licence is bundled in `res/raw/zxing_license.txt`.

For host-side linking tests, set `cp` to the classpath containing ZXing Core 3.5.3 and `org.json:json:20240303`. Pass the desktop link test’s `code.png` to also check QR interoperability.

```bash
src=port/packaging/android/src/io/github/madebyjordan/halo3reloaded
javac --release 8 -cp "$cp" -d build-pc/android-tests "$src"/{ProfileData,ProfileService}.java \
  port/packaging/android/tests/ProfileTest.java
java -cp "build-pc/android-tests:$cp" io.github.madebyjordan.halo3reloaded.ProfileTest
```

The JDK-only checks use synthetic inputs. From the repository root run

```bash
src=port/packaging/android/src/io/github/madebyjordan/halo3reloaded
mkdir -p build-pc/android-tests
javac --release 8 -d build-pc/android-tests "$src"/{DiscImport,Xdvdfs,ShaderBuilder}.java \
  port/packaging/android/tests/ImportTest.java
java -cp build-pc/android-tests io.github.madebyjordan.halo3reloaded.ImportTest
javac --release 8 -cp build-pc/android-tests -d build-pc/android-tests "$src"/DataMove.java \
  port/packaging/android/tests/DataMoveTest.java
java -cp build-pc/android-tests io.github.madebyjordan.halo3reloaded.DataMoveTest
javac --release 8 -d build-pc/android-tests "$src"/TouchPad.java \
  port/packaging/android/tests/TouchPadTest.java
java -cp build-pc/android-tests io.github.madebyjordan.halo3reloaded.TouchPadTest
```

## Verify on a device

Before distributing a build, test a fresh install and a signed upgrade on physical ARM64 hardware. Cover both 4 KiB and 16 KiB page sizes where possible. Use `adb shell getconf PAGE_SIZE` to check the device.

- With an empty Vulkan cache, check that the intro starts without a shader progress screen. Skip ahead and start a local match immediately. Check rendering, input and cache reuse after a restart.
- Check disc import with no existing shader pack. Confirm automatic generation, then relaunch and verify reuse. Cancel a rebuild and verify the original pack still works. Import additional maps, verify the pack updates and check manual pack import.
- Move each data category separately. Compare file hashes, restart, check the active locations and confirm new saves go to the selected folder. Check cancellation, a full drive and a disconnected SD card. Remount the card and refresh before launching.
- Check controller input, a map load, Home and resume, rotation and save persistence.
- In portrait and landscape, check that **Link profile** shows its full border beside the logo and opens the scanner or code entry when tapped near the bottom. Repeat with larger text.
- Check both QR and manual pairing with an Android-enabled account server. Deny camera access and verify manual entry. Verify cancellation and expiry, then link two profiles separately and check progress in each direction after closing the game.
- Start a match using touch alone. Move, aim and fire together, pause, edit the layout, and check it after a restart. Connect a controller while touching the screen and verify that held actions stop. Disconnect the controller to restore the pad. Check motion aiming in both landscape orientations.
- Check the first HD menu text, then play two movies with sound, including pause and resume. These exercise static objects stored in 32-bit game fields.
- Open a campaign terminal and check scrolling in both directions. Compare the same saved film on Android and desktop for simulation drift.
- Try campaign co-op as both host and client. Check loading, a long render wait, the pause menu and returning from Home. Background suspension can still interrupt a session.
- In `adb logcat -s Halo3 AndroidRuntime DEBUG`, look for the game image size on startup. An overlapping mapping message means the device already uses a fixed Xbox memory range. For crashes, keep the matching unstripped `libhalo3.so` from the build directory to resolve game addresses.
