# Download

The [nightly release](https://github.com/D-Modem/gui/releases/tag/nightly)
has the app from the newest build of `main`. A workflow
(`.github/workflows/nightly.yml`) replaces the release one time each day.
When `main` has no new commits, the release does not change.

!!! warning "These builds are not stable releases"
    The files are not signed. Thus Windows SmartScreen and macOS Gatekeeper
    can show a warning before the app starts.

## Select a file

| System | File | What it is |
| --- | --- | --- |
| Windows 95, 98, ME, NT 4.0 and later | [`dmodem-win9x.exe`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-win9x.exe) | The app with the built-in modem. It needs no C runtime DLL. Windows 95 needs Winsock 2. |
| Windows 98 SE, ME, 2000 and later | [`dmodem-win98.exe`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-win98.exe) | The app with the built-in modem, on `msvcrt.dll`. |
| Windows 7 and later | [`dmodem-win7.exe`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-win7.exe) | The app with the built-in modem. |
| Linux, x86_64 (X11) | [`dmodem-win32-linux-x86_64.tar.gz`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-win32-linux-x86_64.tar.gz) | The app on Linux, with the built-in modem. |
| macOS 11 and later on Apple silicon, macOS 10.13 and later on Intel | [`dmodem-macos-universal.dmg`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-macos-universal.dmg) | The app on macOS, with the built-in modem, in a disk image. One app (`D-Modem.app`) for Apple silicon (arm64) and Intel (x86_64). |
| Mac OS X 10.4 and later, PowerPC and Intel | [`dmodem-macosx10.4.dmg`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-macosx10.4.dmg) | The app with the built-in modem, in a disk image. One app (`D-Modem.app`) for PowerPC (G3, G4, G5) and Intel (i386). It is not tested on a Mac yet. |
| Mac OS X 10.4 and later, PowerPC and Intel | [`dmodem-macosx10.4.zip`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-macosx10.4.zip) | The same app in a zip file. Use it if the disk image does not open. |
| Mac OS 9, PowerPC | [`dmodem-win32-macos9.bin`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-win32-macos9.bin) | The app with the built-in modem, in MacBinary format. It is not tested on a Mac yet. |
| Haiku R1/beta6 and later, x86_64 | [`dmodem-win32-haiku-x86_64.tar.gz`](https://github.com/D-Modem/gui/releases/download/nightly/dmodem-win32-haiku-x86_64.tar.gz) | The app on Haiku, with the built-in modem. It needs libusb. |
| All | [`SHA256SUMS`](https://github.com/D-Modem/gui/releases/download/nightly/SHA256SUMS) | The SHA-256 of each file. |

If a file is not in the release, the newest build did not make it. The
notes of the release list the files that are not there.

## Check a file

1. Download the file and `SHA256SUMS` into the same directory.
2. Open a terminal in this directory.
3. Type `sha256sum --check --ignore-missing SHA256SUMS`.

The result for the file must be `OK`.

## Install on Windows

1. Download the `.exe` file for your version of Windows.
2. Double-click the file. The app does not need an installer.
3. If Windows SmartScreen shows a warning, click **More info**, then
   click **Run anyway**.

## Install on macOS

1. Download `dmodem-macos-universal.dmg`. The file is for Macs with
   Apple silicon and for Intel Macs.
2. Double-click the file. A window with `D-Modem.app` opens.
3. Drag `D-Modem.app` to the `Applications` folder.
4. Double-click `D-Modem` in the `Applications` folder.
5. The app is not notarized. Thus macOS can tell you that it cannot
   check the app. Then open **System Settings**, **Privacy & Security**,
   and click **Open Anyway**. Alternatively, in a terminal, type
   `xattr -dr com.apple.quarantine /Applications/D-Modem.app`.

`D-Modem.app` also has `dmodemd`, in `D-Modem.app/Contents/MacOS`. The
app uses it when the built-in modem is off.

## Install on Mac OS X 10.4 to 10.6

1. Download `dmodem-macosx10.4.dmg`. The file is for PowerPC Macs and
   for Intel Macs.
2. Double-click the file. A window with `D-Modem.app` opens.
3. Drag `D-Modem.app` to the `Applications` folder.
4. Double-click `D-Modem` in the `Applications` folder.

If the disk image does not open, download `dmodem-macosx10.4.zip`.
Double-click the file: the Finder extracts `D-Modem.app`.

## Install on Mac OS 9

1. Download `dmodem-win32-macos9.bin`. The file is for PowerPC Macs.
2. Decode the file with StuffIt Expander. The file is in MacBinary
   format.
3. Double-click the app. The app needs 16 MB of memory.

## Install on Linux

1. Install the libraries. On Ubuntu 24.04, type
   `sudo apt install libx11-6 libusb-1.0-0 libasound2t64`.
2. Download `dmodem-win32-linux-x86_64.tar.gz`.
3. Extract the file. Type `tar -xzf dmodem-win32-linux-x86_64.tar.gz`.
4. Start the app. Type `./dmodem-win32`.

## Install on Haiku

1. Install libusb. In a Terminal, type `pkgman install libusb`.
2. Download `dmodem-win32-haiku-x86_64.tar.gz`.
3. Extract the file. Type `tar -xzf dmodem-win32-haiku-x86_64.tar.gz`.
4. Start the app. Type `./dmodem-win32`.

For more information, refer to [The app on Haiku](haiku.md).

## Build the app

To build the app from the source code, refer to [Building](building.md).
