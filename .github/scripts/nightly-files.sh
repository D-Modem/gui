#!/usr/bin/env bash
# nightly-files.sh: the files and the release notes of the nightly
# pre-release of gui.
#
# The shared Nightly workflow (D-Modem/.github, nightly.yml) runs this
# script in the root of the checkout. The artifacts of the build.yml
# run are in dl/<artifact>/. It gives SHA (the commit), RUN_BUILD_YML (the build.yml run),
# GH_TOKEN and GH_REPO.
#
# The script copies the files to publish into out/ and writes the
# release notes to notes.md. The workflow then adds SHA256SUMS to out/
# and publishes the release.
set -euo pipefail

mkdir -p out
: > missing
# take ARTIFACT FILE [NAME]: copy a file of an artifact to out/, or list
# it as missing
take() {
  if [ -f "dl/$1/$2" ]; then cp "dl/$1/$2" "out/${3:-$2}"; else echo "- \`${3:-$2}\`" >> missing; fi
}
take dmodem-windows-9x dmodem.exe dmodem-win9x.exe
take dmodem-windows-98 dmodem.exe dmodem-win98.exe
take dmodem-windows dmodem.exe dmodem-win7.exe
take dmodem-win32-linux dmodem-win32-linux-x86_64.tar.gz
take dmodem-win32-macos-universal dmodem-macos-universal.dmg
take dmodem-win32-macosx-legacy-dmg dmodem-macosx10.4.dmg
take dmodem-win32-macosx-legacy dmodem-macosx10.4.zip
take dmodem-win32-macos9 dmodem-win32-macos9.bin
take dmodem-haiku dmodem-haiku-x86_64.tar.gz
{
  echo "The newest build of \`main\`, from commit $SHA ([build run]($GITHUB_SERVER_URL/$GH_REPO/actions/runs/$RUN_BUILD_YML))."
  echo "This is not a stable release. The files are not signed."
  echo
  echo "| File | What it is |"
  echo "| --- | --- |"
  echo "| \`dmodem-win9x.exe\` | The Windows app with the modem built in, for Windows 95, 98, ME, NT 4.0 and later (no C runtime DLL; Windows 95 needs Winsock 2) |"
  echo "| \`dmodem-win98.exe\` | The Windows app with the modem built in, for Windows 98 SE, ME, 2000 and later (on msvcrt.dll) |"
  echo "| \`dmodem-win7.exe\` | The Windows app for Windows 7 and later, with the modem built in |"
  echo "| \`dmodem-win32-linux-x86_64.tar.gz\` | The app on Linux (X11) with the modem built in, x86_64 |"
  echo "| \`dmodem-macos-universal.dmg\` | The app on macOS with the modem built in: D-Modem.app (with \`dmodemd\`) in a disk image, for Apple silicon (arm64, macOS 11 and later) and Intel (x86_64, macOS 10.13 and later) |"
  echo "| \`dmodem-macosx10.4.dmg\` | The app on Mac OS X 10.4 (Tiger) and later with the modem built in: D-Modem.app (with \`dmodemd\`) in a disk image, for PowerPC and Intel (i386). Not tested on a Mac yet |"
  echo "| \`dmodem-macosx10.4.zip\` | The same D-Modem.app for Mac OS X 10.4 in a zip file, if the disk image does not open |"
  echo "| \`dmodem-win32-macos9.bin\` | The app on Mac OS 9 (PowerPC) with the modem built in, in MacBinary. Not tested on a Mac yet |"
  echo "| \`dmodem-haiku-x86_64.tar.gz\` | The app on Haiku R1/beta6 and later with the modem built in, x86_64. Needs \`pkgman install libusb\` |"
  echo "| \`SHA256SUMS\` | The SHA-256 of each file |"
  if [ -s missing ]; then
    echo
    echo "This build did not make these files:"
    cat missing
  fi
} > notes.md
