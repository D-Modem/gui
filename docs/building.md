# Building

The app is one Win32 app (`windows/`). It builds for Windows, and for
Linux and macOS over the portable Win32 layer of clang-retro MFC
(`winport/`). The submodule `external/D-Modem` gives the built-in modem.
Refer to [The built-in modem](embedded-modem.md).

## Windows

We build the app for Windows with clang-retro. Get its toolchain
package (`clang-retro-linux-x86_64.tar.xz` or `clang-retro-windows-x86_64.zip`,
from the [nightly release](https://github.com/clang-retro/toolchain/releases/tag/nightly)).
Then set `CLANG_RETRO` to the directory of the package. Each build needs the
submodule (`git submodule update --init`) for the built-in modem:

    # Windows 95, 98, ME, NT 4.0 and later (no C runtime DLL), with the built-in modem
    cmake -S . -B build/win9x -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCLANG_RETRO=/opt/clang-retro -DCMAKE_TOOLCHAIN_FILE=cmake/clang-retro.cmake
    cmake --build build/win9x

    # Windows 98 SE, ME, 2000 and later, with the built-in modem
    cmake -S . -B build/win98 -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCLANG_RETRO=/opt/clang-retro -DCMAKE_TOOLCHAIN_FILE=cmake/clang-retro.cmake \
        -DCLANG_RETRO_CONFIG=win98
    cmake --build build/win98

    # Windows 7 and later, with the built-in modem
    cmake -S . -B build/win7 -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCLANG_RETRO=/opt/clang-retro -DCMAKE_TOOLCHAIN_FILE=cmake/clang-retro.cmake \
        -DCLANG_RETRO_CONFIG=win7
    cmake --build build/win7

The app is in `windows/dmodem.exe` of the build directory. MSVC
(`cmake -S . -B build -A Win32`) and MinGW also build the same code.

## Linux and macOS

Get [clang-retro MFC](https://github.com/clang-retro/mfc),
clang and `llvm-rc` (on macOS, `brew install llvm`). For the built-in
modem, get the D-Modem submodule (`git submodule update --init`). On
Linux, also install `libusb-1.0-0-dev` and `libasound2-dev`. Then:

    cmake -S . -B build -DDMODEM_GUI_WINPORT=ON -DCLANG_RETRO_MFC=/path/to/mfc \
        -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
    cmake --build build --target dmodem-win32 && ./build/winport/dmodem-win32

On Linux, `cmake --install build` installs the app, its desktop entry,
its icon and the firmware of the MultiTech MT9234MU (`firmware/`).

On macOS, the build makes an application bundle, `build/winport/D-Modem.app`.
Start it with `open build/winport/D-Modem.app`, or double-click it in
the Finder. The bundle has these files:

| File | What it is |
| --- | --- |
| `Contents/Info.plist` | The bundle's data, from `winport/data/Info.plist.in` |
| `Contents/MacOS/D-Modem` | The app |
| `Contents/MacOS/dmodemd` | `dmodemd` of the D-Modem submodule. The app uses it when the built-in modem is off. To build no `dmodemd`, set `-DDMODEM_GUI_BUNDLE_DMODEMD=OFF`. |
| `Contents/Resources/dmodem.icns` | The icon, from `tools/icons.py` |

The build signs the bundle ad hoc (`codesign --sign -`), because a Mac
with Apple silicon does not start a program that has no signature.

On macOS, the app is for the architecture of the Mac. To build the app
for an Intel Mac on a Mac with Apple silicon, add
`-DCMAKE_OSX_ARCHITECTURES=x86_64` to the first command. Set one
architecture only. To make one app for both, build the app for arm64
and for x86_64. Then join the programs of the two bundles, and sign the
bundle again:

    cp -R build-arm64/winport/D-Modem.app .
    for n in D-Modem dmodemd; do
        lipo -create build-arm64/winport/D-Modem.app/Contents/MacOS/$n \
            build-x86_64/winport/D-Modem.app/Contents/MacOS/$n \
            -output D-Modem.app/Contents/MacOS/$n
    done
    codesign --force --sign - D-Modem.app/Contents/MacOS/dmodemd
    codesign --force --sign - D-Modem.app

The nightly has this app in a disk image (`dmodem-macos-universal.dmg`).
CI makes the disk image with [dmgbuild](https://github.com/dmgbuild/dmgbuild)
and `winport/dmg-settings.py`. The settings put the app, a link to
`Applications` and a background in the window. The background is
`assets/dmg-background.svg`. To change it, edit the SVG, then type
`node tools/dmg_background.js` to make the PNG files in `winport/data`.

## Haiku

You build the app for Haiku (x86_64) on Linux, with clang and a sysroot
of Haiku's packages. Refer to [The app on Haiku](haiku.md#build).

## Mac OS X 10.4 and later (PowerPC and Intel)

The app for Mac OS X 10.4 (Tiger) and later builds on Linux. It uses the
Mac OS X 10.0-10.5 port of clang-retro MFC and the toolchain file
`cmake/macosx-legacy.cmake`. You need these items:

- clang of [clang-retro/llvm](https://github.com/clang-retro/llvm) (its
  `llvm-prebuilt` release). The clang of the clang-retro toolchain package can be too
  old: it must have emulated TLS for Mac OS X 10.4.
- The `macosx10.4` sysroot of the clang-retro toolchain releases: in a checkout of
  [clang-retro/toolchain](https://github.com/clang-retro/toolchain), run
  `sh packaging/get-toolchain.sh -s macosx10.4 DIR`. It has libc++, the
  builtins and `MacOSX10.4.sdk`, the 10.4 SDK of
  [clang-retro/macosx-sdk](https://github.com/clang-retro/macosx-sdk).
  No file from Apple is in it.
- Optional: a newer 10.4 SDK from a macosx-sdk checkout. Run
  `OUT=DIR sh build-sysroot.sh 10.4` in macosx-sdk, then set
  `MACOSX_LEGACY_SDK=DIR/macosx10.4`. CI does this, so that it uses the
  latest headers of macosx-sdk.
- Apple's `ld64` and `ar` for PowerPC: `PREFIX=DIR sh scripts/build-cctools-ppc.sh`
  in dos-sdk. This `ld64` also links for i386.

Build the app one time for each processor (`powerpc` and `i386`):

    export MACOSX_LEGACY_LLVM=/path/to/llvm MACOSX_LEGACY_SYSROOT=/path/to/macosx10.4 \
        MACOSX_LEGACY_CCTOOLS=/path/to/cctools-ppc
    cmake -S . -B build/powerpc -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/macosx-legacy.cmake \
        -DMACOSX_LEGACY_ARCH=powerpc -DCLANG_RETRO_MFC=/path/to/mfc -DDMODEM_GUI_WINPORT=ON
    cmake --build build/powerpc --target dmodem-win32

Each build makes an application bundle, `build/<processor>/winport/D-Modem.app`,
with `dmodemd` in it. Its icon is `winport/data/dmodem-legacy.icns`:
Mac OS X 10.4 reads no PNG icons. Then join the programs of the two
bundles into one fat bundle:

    cp -R build/powerpc/winport/D-Modem.app .
    for n in D-Modem dmodemd; do
        $MACOSX_LEGACY_CCTOOLS/bin/powerpc-apple-darwin8-lipo -create \
            build/powerpc/winport/D-Modem.app/Contents/MacOS/$n \
            build/i386/winport/D-Modem.app/Contents/MacOS/$n -output D-Modem.app/Contents/MacOS/$n
    done

Mac OS X 10.4 needs no signature. The nightly has this bundle in a disk
image (`dmodem-macosx10.4.dmg`) and in a zip file (`dmodem-macosx10.4.zip`).
A Mac makes the disk image (`hdiutil`), with the same settings as for
macOS and the background `winport/data/dmg-background-legacy.png`.

Mac OS X 10.0 on PowerPC is not complete yet. To try it, set
`MACOSX_LEGACY_VERSION=10.0`, `MACOSX_LEGACY_SYSROOT` to the `macosx10.0`
sysroot of the clang-retro toolchain releases (libc++ for 10.0), and `MACOSX_LEGACY_SDK` to a 10.0
sysroot of clang-retro/macosx-sdk with libc99 in it
(`scripts/build-c99-macosx.sh` of dos-sdk). Copy
`lib/darwin/libclang_rt.ppc_osx.a` of that sysroot into
`lib/darwin` of the resource directory of clang
(`clang -print-resource-dir`). The link stops because the C library of
10.0 does not have some functions.

`cmake/macosx-legacy/` has the fixes for headers of the 10.4 SDK
(`time.h`, `signal.h` and `net/if.h`). The built-in modem needs D-Modem
with the changes for 10.4 to 10.6 (`docs/macos-details.md` in D-Modem).

## Mac OS 9 (PowerPC)

The app for the classic Mac OS on PowerPC builds on Linux. It uses the
Toolbox backend of clang-retro MFC and the toolchain file
`cmake/macos9.cmake`. You need these items:

- clang of [clang-retro/llvm](https://github.com/clang-retro/llvm) (its
  `llvm-prebuilt` release).
- A [clang-retro/mac-sdk](https://github.com/clang-retro/mac-sdk)
  checkout with its PowerPC libraries in `lib/`. Build them with
  `runtime/build.sh`, `runtime/build-libc.sh` (it needs a
  [clang-retro/picolibc](https://github.com/clang-retro/picolibc)
  checkout) and `runtime/build-libstdcxx.sh` (it needs the GCC 15.2.0
  release and the libunwind of clang-retro/llvm). mac-sdk's
  `docs/cxx.md` tells more.

Build the app:

    export MACOS9_LLVM=/path/to/llvm MACOS9_SDK=/path/to/mac-sdk
    cmake -S . -B build/os9 -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/macos9.cmake \
        -DCLANG_RETRO_MFC=/path/to/mfc -DDMODEM_GUI_WINPORT=ON \
        -DDMODEM_GUI_EMBED=ON -DDMODEM_GUI_SSH=OFF
    cmake --build build/os9 --target dmodem-win32

The result is `build/os9/winport/dmodem-win32.bin`, an application in
MacBinary format. `mac-sdk/tools/macapp.py` links it. The memory
partition of the app is 16 MB (`MACOS9_APP_SIZE`, in KB).

These items are different on Mac OS 9:

- There is no SSH (`DMODEM_GUI_SSH=OFF`).
- There is no debug information. Clang cannot write DWARF into XCOFF
  objects.
- `cmake/Platform/MacOS9.cmake` gives the CMake system `MacOS9`. The
  built-in modem needs D-Modem with the changes for this system
  (`docs/macos-details.md` in D-Modem).

## The library only

With no `DMODEM_GUI_WINPORT`, a build on Linux or macOS makes only
libdmodemctl, libdmodemssh and their tests. You do not need clang-retro
MFC for this build:

    cmake -S . -B build && cmake --build build && ctest --test-dir build

You can also use `make`. The `Makefile` only calls CMake:

    make                       # cmake -B build, then cmake --build build
    make <target>...           # build only these targets
    make test                  # build, then run the tests (ctest)
    sudo make install          # cmake --install build
    sudo make install <name>   # install only this component (make components)

For a cross build, give the settings to `make`. For example:
`make BUILD_DIR=build/win98 TOOLCHAIN=cmake/clang-retro.cmake CMAKE_ARGS="-DCLANG_RETRO_CONFIG=win98"`.
The comments at the top of the `Makefile` tell about all settings.

## Notes

The first CMake build downloads libssh and mbedTLS for SSH. This always
occurs on Windows and macOS. Use `-DDMODEM_GUI_SSH=OFF` for a build with
no SSH. On Linux, it occurs if the libssh of the system
is older than 0.11.

The Settings page needs a dmodemd with AT!M (the main branch of D-Modem
since D-Modem/D-Modem#103). The other pages operate with all versions of
D-Modem 1.0.

## Updates from D-Modem

The workflow `.github/workflows/d-modem-bump.yml` keeps the submodule
`external/D-Modem` on the main branch of D-Modem. It starts when the main
branch of D-Modem changes, one time each day, or when you start it
manually. It opens a pull request that moves the submodule. Build
(`.github/workflows/build.yml`) builds and tests the app in that pull
request. The workflow does not merge the pull request: a person reviews
it and merges it when all checks pass. Then Build runs on `main`, and the
next nightly release has the new app. The workflow needs
a `DMODEM_BUMP_TOKEN` secret. The header of the workflow gives the
necessary permissions.
