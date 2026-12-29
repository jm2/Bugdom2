# How to build Bugdom 2

## The easy way: build.py (automated build script)

`build.py` can configure, build, and package the game from a fresh clone in a single command. It works on macOS, Windows, and Linux with Git, Python 3, CMake, and suitable C and C++ compilers installed.

```
git clone --recurse-submodules https://github.com/jm2/Bugdom2.git
cd Bugdom2
python3 build.py
```

With no step flags, `build.py` runs the complete pipeline, including packaging. To stop after compiling the executable, run:

```
python3 build.py --dependencies --configure --build
```

If you already cloned without `--recurse-submodules`, populate the pinned source dependencies with:

```
git submodule update --init --recursive
```

The repository pins SDL3 and Pomme as submodules. All platforms share the shader-based OpenGL ES 3.0 / desktop core OpenGL 3.3+ renderer (Windows/Linux require OpenGL 3.3 core, macOS requires OpenGL 4.1 core, and mobile targets require OpenGL ES 3.0). The default build compiles the pinned `extern/SDL3` checkout on every platform, so it does not silently select a different system SDL release. When updating a gitlink, review the dependency's license files and keep `THIRD-PARTY-LICENSES.md` in sync.

If you want to build the game **manually** instead, the rest of this document describes how to do just that on each of the big 3 desktop operating systems.

## How to build the game manually on macOS

1. Install the prerequisites:
    - Xcode (preferably the latest version)
    - [CMake](https://formulae.brew.sh/formula/cmake) 3.21+ (installing via Homebrew is recommended)
    - Python 3 (for the tests; or configure with `-DBUILD_TESTING=OFF` to build only the game)
1. Clone the repo **recursively**:
    ```
    git clone --recurse-submodules https://github.com/jm2/Bugdom2.git
    cd Bugdom2
    ```
1. Prep the Xcode project:
    ```
    cmake -G Xcode -S . -B build
    ```
1. Now you can open `build/Bugdom2.xcodeproj` in Xcode, or you can just go ahead and build the game:
    ```
    cmake --build build --config RelWithDebInfo
    ```
1. The game gets built in `build/RelWithDebInfo/Bugdom2.app`. Enjoy!

## How to build the game manually on Windows

1. Install the prerequisites:
    - Visual Studio 2026 with the C++ toolchain (Visual Studio 2022 also works: pass `-G "Visual Studio 17 2022"` instead)
    - [CMake](https://cmake.org/download/) 4.2+ for the Visual Studio 2026 generator (3.21+ is enough for Visual Studio 2022).
      `build.py` doesn't pass `-G` on Windows, so CMake picks the newest Visual Studio installed.
    - [Python 3](https://www.python.org/downloads/) (for the tests; or configure with `-DBUILD_TESTING=OFF` to build only the game)
1. Clone the repo **recursively**:
    ```
    git clone --recurse-submodules https://github.com/jm2/Bugdom2.git
    cd Bugdom2
    ```
1. Prep the Visual Studio solution:
    ```
    cmake -G "Visual Studio 18 2026" -A x64 -S . -B build
    ```
1. Now you can open `build/Bugdom2.sln` in Visual Studio, or you can just go ahead and build the game:
    ```
    cmake --build build --config Release
    ```
1. The game gets built in `build/Release/Bugdom2.exe`. Enjoy!

## How to build the game manually on Linux et al.

1. Install the prerequisites from your package manager:
    - C17 and C++20 compilers
    - CMake 3.21+
    - `pkg-config`
    - Python 3 (for the tests; or configure with `-DBUILD_TESTING=OFF` to build only the game)
    - OpenGL development libraries (e.g. "libgl1-mesa-dev" on Ubuntu)
    - SDL3's build dependencies, since SDL is built from source: see
      `extern/SDL3/docs/README-linux.md` in the pinned SDL checkout.
      On Debian/Ubuntu, this is what CI installs:
      ```
      sudo apt install libasound2-dev libpulse-dev libaudio-dev libjack-dev libsndio-dev \
          libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev \
          libxss-dev libxtst-dev libxkbcommon-dev libdrm-dev libgbm-dev libgl1-mesa-dev \
          libgles2-mesa-dev libegl1-mesa-dev libdbus-1-dev libibus-1.0-dev libudev-dev \
          fcitx-libs-dev libpipewire-0.3-dev libwayland-dev libdecor-0-dev liburing-dev
      ```
1. Clone the repo **recursively**:
    ```
    git clone --recurse-submodules https://github.com/jm2/Bugdom2.git
    cd Bugdom2
    ```
1. Build the game:
    ```
    cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
    cmake --build build
    ```
    SDL3 is built from the `extern/SDL3` submodule by default. Distribution packagers can
    opt into an installed SDL with `-DBUILD_SDL_FROM_SOURCE=OFF`; the installed package
    must provide a compatible `SDL3Config.cmake`.
    If you'd like to enable runtime sanitizers, append `-DSANITIZE=1` to the **first** `cmake` call above.
1. The game gets built in `build/Bugdom2`. Enjoy!

### Renderer options

- `-DB2_USE_GLES3=ON` (Linux): render through OpenGL ES 3.0 instead of desktop OpenGL, as the mobile builds do.
- `-DB2_LEGACY_GL=ON` (desktop only): build the original fixed-function OpenGL renderer, for A/B comparisons. CI checks that the shader renderer draws the same frames.

### Linux packages

`python3 build.py --deb` and `--rpm` build native packages through CPack with an FHS layout (`/usr/lib/bugdom2`, `/usr/share/bugdom2/Data`, and a `bugdom2` launcher in `/usr/bin`). `packaging/PKGBUILD` builds the Arch package and `packaging/flatpak/io.jor.bugdom2.yml` the Flatpak; both are built by the release workflow.

## How to build for mobile (iOS / tvOS / Android)

The mobile/TV builds are produced by dedicated scripts (they are **not** part of `build.py`). They target **sideloading / GitHub Releases**, not the App Store or Google Play. Every platform builds the same pinned `extern/SDL3` checkout. Updating SDL means moving that gitlink to a reviewed official SDL release tag, updating the SDL Java glue in `AndroidBuild/app/src/main/java/org/libsdl/app/` to the same release, and rebuilding every target.

### iOS / tvOS (macOS with Xcode 15+ required)

```
./build_ios.sh  simulator    # or: device
./build_tvos.sh simulator    # or: device
```

A device build can be packaged as a sideloadable **unsigned** artifact:

```
PACKAGE=1 CODE_SIGNING_ALLOWED=NO ./build_ios.sh  device   # -> Bugdom2-<ver>-ios-unsigned.ipa
PACKAGE=1 CODE_SIGNING_ALLOWED=NO ./build_tvos.sh device   # -> Bugdom2-<ver>-tvos-unsigned.zip
```

The unsigned `.ipa` / `.app` must be re-signed (AltStore / Sideloadly, or your own Apple ID in Xcode) before it will install on hardware. `build_ios.sh` fetches and SHA-256 verifies prebuilt ANGLE Metal XCFrameworks from `jm2/angle-ios` into the gitignored `cache/angle-ios/` directory (set `ANGLE_IOS_DIR` to override with a local directory); tvOS uses Apple's native OpenGL ES 3.0 framework. See [iOSBuild/README.md](iOSBuild/README.md) for the full iOS walkthrough, manual CMake steps, and troubleshooting.

On tvOS, settings, high scores and saved games are kept in `NSUserDefaults`, because apps there have no persistent documents folder.

### Android (Android SDK + NDK 29.0.14206865 required)

```
./build_android.sh           # builds x86_64 + arm64-v8a, then assembles a debug APK
./build_android.sh run       # also installs + launches on a connected device/emulator
```

`JAVA_HOME`, `ANDROID_HOME`, and the pinned NDK are auto-detected from a standard Android Studio install; set them explicitly if the build can't find them. Both wrappers require Ninja and share the same CMake generator, so switching shells preserves compatible incremental builds. Windows users can run `build_android.ps1`, which enforces the same SDK/NDK and staging rules. Environment knobs: `ABIS="arm64-v8a"` limits which supported ABIs are built, `GRADLE_TASK=assembleRelease` selects a different Gradle assembly task, and `SKIP_GRADLE=1` provides a local native-only compile check. Pull-request CI assembles and lints both arm64-v8a Debug and x86_64 Release APKs.

The game's `Data` folder is packed into the APK with a manifest (`Data/files.txt`) and a content hash (`Data/content.sha256`). On first launch, and whenever the hash changes, the game extracts it to app-private storage.

### Platform art

`tools/MakePlatformArt.py` regenerates the Android launcher icons and TV banners, the iOS App Store icon, and the tvOS layered icon and top shelf images from `packaging/io.jor.bugdom2.png` and `illustration.webp`. It needs Pillow. `tools/MakeTouchSprites.py` draws the touch-control sprites in `Data/Sprites/Touch`.

## CI release signing secrets

`.github/workflows/ReleaseBuilds.yml` starts production builds when a `vMAJOR.MINOR.PATCH` tag is pushed and requires the Android keystore secrets. The tag must match `version.properties`, and the newest `<release>` in `packaging/io.jor.bugdom2.appdata.xml` must name the same version. Every build must succeed before a complete, checksummed artifact bundle is uploaded to a draft GitHub Release on this repository; publication happens only after downloading and verifying every draft asset. Failed builds or uploads leave no public incomplete release. Re-run the failed workflow to retry; already public releases are never overwritten. For macOS, it uses Developer-ID signing + notarization when all six Apple secrets are configured, and falls back to an ad-hoc-signed, un-notarized `-unsigned.dmg` disk image when none are set; a partial Apple secret set fails the release instead of silently downgrading. Manual workflow runs are smoke builds and label credential-dependent outputs as **unsigned**. The iOS and tvOS jobs intentionally emit unsigned sideload artifacts that must be re-signed before installation on hardware.

| Secret | Used for |
|--------|----------|
| `APPLE_CODE_SIGN_IDENTITY` | macOS `.app` / SDL codesigning identity |
| `APPLE_DEVELOPER_CERTIFICATE_P12_BASE64` / `…_PASSWORD` | macOS signing certificate (base64 `.p12` + password) |
| `APPLE_NOTARIZATION_USERNAME` / `…_PASSWORD` | macOS notarization (notarytool) |
| `APPLE_DEVELOPMENT_TEAM` | macOS notarization team ID |
| `ANDROID_SIGNING_KEY` | base64 Android release keystore |
| `ANDROID_KEY_ALIAS` / `ANDROID_KEYSTORE_PASSWORD` / `ANDROID_KEY_PASSWORD` | Android keystore alias + passwords |

(Note: `SECRETS.md` in the repo root documents in-game cheat codes, **not** these CI secrets.)

To cut a release: bump `GAME_VERSION` (and `ANDROID_VERSION_CODE` / `APPLE_BUILD_NUMBER`) in `version.properties`, add a matching `<release>` to the AppStream metainfo and a dated entry to `CHANGELOG.md`, merge, then push the tag `v<GAME_VERSION>`.

## Licensing packaged builds

Distributions must include both [LICENSE.md](LICENSE.md) and [THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md). The latter contains the notices for the pinned SDL3 and Pomme sources and for directly vendored support code and data. A system-provided SDL package remains subject to that package’s own license-distribution rules.

## Tests

`cmake -DBUILD_TESTING=ON` (the default for top-level builds) registers the CTest suite: the touch-control unit tests, Android asset extraction and build-wrapper tests, the release publisher, version metadata, and `strings.csv` alignment with the `LocStrID` enum. Run it with `ctest --test-dir build --output-on-failure`.

### Startup smoke tests

The developer options

```
Bugdom2 --level N --smoke-test-frames F [--smoke-fixed-fps R] [--smoke-seed S]
```

boot straight into level N (1–10), skipping the title screens and the level intro, run F gameplay frames (1–100000) with a fixed timestep (60 Hz unless `--smoke-fixed-fps` says otherwise) and a fixed random seed, print `SMOKE: PASS (...)`, and quit. A smoke run that ends before printing its completion line exits with status 1. Environment knobs:

- `B2_SMOKE_TOUCH_PREVIEW=1` (or `floating`) shows the touch overlay without a touchscreen.
- `B2_SMOKE_FRAME_DUMP=path.ppm` writes the last frame (or frame `B2_SMOKE_FRAME_DUMP_INDEX`) as a PPM image.

On Linux, `python3 Tests/StartupSmokeTests.py <path-to-Bugdom2>` boots every level with SDL's offscreen video and dummy audio backends, with and without the touch overlay, and checks that malformed command lines are rejected. `python3 Tests/VerifySmokeFrames.py <binary> [<other-binary>]` checks that frames are really rendered, and that two builds (for example OpenGL 3.3 core and OpenGL ES 3.0, or the shader and fixed-function renderers) draw the same frames. CI runs the smoke test on an ASan/UBSan build; leak detection is disabled there because Mesa/EGL keeps process-lifetime driver allocations.
