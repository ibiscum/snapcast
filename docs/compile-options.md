# Compile Options Reference

This document lists the CMake compile-time options available in this repository, with defaults, meaning, and dependencies/constraints.

Source of truth: [CMakeLists.txt](/opt/data/snapcast/CMakeLists.txt).

## Usage

Pass options at configure time:

```sh
cmake -S . -B build -D<OPTION>=ON
```

Examples:

```sh
cmake -S . -B build -DBUILD_TESTS=ON -DBUILD_WITH_PULSE=ON
cmake -S . -B build -DBUILD_CLIENT=ON -DBUILD_SERVER=OFF
```

## Global build options

| Option | Default | Description | Dependencies / constraints |
|---|---:|---|---|
| `BUILD_SHARED_LIBS` | `ON` | Build shared libraries/targets. | At least one of `BUILD_SHARED_LIBS` or `BUILD_STATIC_LIBS` must be `ON`. |
| `BUILD_STATIC_LIBS` | `ON` | Build static libraries/targets. | At least one of `BUILD_SHARED_LIBS` or `BUILD_STATIC_LIBS` must be `ON`. |
| `BUILD_TESTS` | `OFF` | Build test targets in [`test/`](/opt/data/snapcast/test). | Requires test dependencies used by test targets. |
| `WERROR` | `OFF` | Treat compiler warnings as errors. | Applied to current compiler flags (`/WX` on MSVC, `-Werror` otherwise). |
| `ASAN` | `OFF` | Enable AddressSanitizer. | Non-MSVC path in current CMake logic. |
| `TSAN` | `OFF` | Enable ThreadSanitizer. | Non-MSVC path in current CMake logic. |
| `UBSAN` | `OFF` | Enable UndefinedBehaviorSanitizer. | Non-MSVC path in current CMake logic. |
| `TIDY` | `OFF` | Enable `clang-tidy` integration. | Requires `clang-tidy` in `PATH`. |

## Product/component options

| Option | Default | Description | Dependencies / constraints |
|---|---:|---|---|
| `BUILD_SERVER` | `ON` (non-Windows) | Build Snapserver. | Not declared on Windows in current CMake (`BUILD_SERVER` unavailable there). |
| `BUILD_CLIENT` | `ON` | Build Snapclient. | At least one of `BUILD_CLIENT` or `BUILD_SERVER` must be `ON`. |

## Feature options

| Option | Default | Description | Dependencies / constraints |
|---|---:|---|---|
| `BUILD_WITH_SSL` | `ON` | Enable TLS/SSL support. | Requires OpenSSL (`find_package(OpenSSL)` or Android `openssl` package). |
| `BUILD_WITH_ALSA` | `ON` (`OFF` on OpenBSD) | Enable ALSA support. | Used on non-Windows/non-Android paths; requires `alsa` pkg-config module when enabled. |
| `BUILD_WITH_FLAC` | `ON` | Enable FLAC support. | Non-Android: requires `flac` pkg-config module when enabled. |
| `BUILD_WITH_VORBIS` | `ON` | Enable Vorbis support. | Non-Android: attempts `vorbis` module; `vorbisenc` is required when this option is `ON`. |
| `BUILD_WITH_TREMOR` | `OFF` | Enable Tremor (fixed-point Vorbis decode path). | Non-Android: attempts `vorbisidec` module. If `BUILD_WITH_VORBIS` or `BUILD_WITH_TREMOR` is `ON`, `ogg` is required. |
| `BUILD_WITH_OPUS` | `ON` | Enable Opus support. | Non-Android: requires `opus` pkg-config module when enabled. |
| `BUILD_WITH_AVAHI` | `ON` | Enable Avahi/mDNS discovery support. | Non-macOS non-Windows non-Android path; requires `avahi-client` pkg-config module when enabled. |
| `BUILD_WITH_EXPAT` | `ON` | Enable Expat XML support. | Non-Android: requires `expat` pkg-config module when enabled. |
| `BUILD_WITH_PULSE` | `OFF` | Enable PulseAudio client support. | Non-Android non-Windows path; requires `libpulse` pkg-config module when enabled. |
| `BUILD_WITH_JACK` | `OFF` | Enable JACK support. | Non-Android non-Windows path; requires `jack` pkg-config module when enabled. |
| `BUILD_WITH_PIPEWIRE` | `OFF` | Enable PipeWire support. | Non-Android non-Windows path; requires `libpipewire-0.3 >= 0.3.19` pkg-config module when enabled. |
| `BUILD_WITH_SDL2` | `OFF` | Enable SDL2 audio support. | Non-Android non-Windows path; requires `sdl2` pkg-config module when enabled. |
| `BUILD_WITH_SOXR` | `ON` | Enable Soxr resampling support. | Non-Android: requires `soxr` pkg-config module when enabled. |

## Non-option configure variables used by the build

These are not declared with `option(...)` but are consumed by CMake logic.

| Variable | Purpose | Notes |
|---|---|---|
| `BOOST_ROOT` | Hint path for Boost discovery. | Useful when system Boost config package is not in default search paths. |
| `ARCH` | Adds `-march=<ARCH>` to C++ flags. | Applied when provided. |
| `REVISION` | Adds compile definition `REVISION="<value>"`. | Optional metadata/version embedding. |
| `CMAKE_INSTALL_BINDIR` / `LIBDIR` / `INCLUDEDIR` | Install output directories. | Standard GNUInstallDirs cache variables. |

## Cross-option constraints enforced by CMake

The current CMake configuration errors out when:

1. `BUILD_SHARED_LIBS=OFF` **and** `BUILD_STATIC_LIBS=OFF`.
2. `BUILD_CLIENT=OFF` **and** `BUILD_SERVER=OFF`.

## Platform-specific behavior notes

- **Windows**
  - `BUILD_SERVER` is not provided in current CMake logic.
  - Several codec compile definitions are set in the Windows block.
- **macOS**
  - Bonjour/mDNS support is enabled through platform logic; Avahi-specific option flow is not used there.
- **Android**
  - Android dependency discovery uses `find_package(... CONFIG)` for several libs and sets related compile definitions in the Android block.
- **OpenBSD**
  - `BUILD_WITH_ALSA` defaults to `OFF`.
