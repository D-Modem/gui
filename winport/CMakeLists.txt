# The Windows app (windows/) for Linux, macOS and Haiku, over the
# portable Win32 layer of clang-retro MFC (libwinport, in port/ of that
# project).
#
#   cmake -B build -DDMODEM_GUI_WINPORT=ON -DCLANG_RETRO_MFC=/path/to/mfc \
#         -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
#
# Haiku, from Linux (cmake/haiku.cmake and docs/haiku.md):
#
#   cmake -B build -DDMODEM_GUI_WINPORT=ON -DCLANG_RETRO_MFC=/path/to/mfc \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/haiku.cmake -DHAIKU_SYSROOT=/path/to/sysroot
enable_language(CXX)

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "DMODEM_GUI_WINPORT: use clang++ (libwinport is built with clang)")
endif()
if(NOT CLANG_RETRO_MFC OR NOT EXISTS "${CLANG_RETRO_MFC}/port/include/windows.h")
  message(FATAL_ERROR "DMODEM_GUI_WINPORT: set CLANG_RETRO_MFC to a clang-retro MFC checkout")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
# (Homebrew's LLVM has llvm-rc; Xcode does not)
find_program(DMODEM_LLVM_RC NAMES llvm-rc llvm-rc-20 llvm-rc-19 llvm-rc-18
  HINTS ${MACOSX_LEGACY_LLVM}/bin /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin REQUIRED)
# The compiler alone, with no arguments (cmake/macosx-legacy.cmake gives
# the target as an argument of the compiler)
list(GET CMAKE_CXX_COMPILER 0 _winport_cxx)

# The target triple of the layer's Makefile. On macOS, the
# architecture is CMAKE_OSX_ARCHITECTURES when it is set, else the
# architecture of this Mac. Thus a Mac with Apple silicon can build the
# app for an Intel Mac: -DCMAKE_OSX_ARCHITECTURES=x86_64. The layer
# builds for one architecture only.
set(_winport_arch "${CMAKE_SYSTEM_PROCESSOR}")
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
  list(LENGTH CMAKE_OSX_ARCHITECTURES _n_archs)
  if(NOT _n_archs EQUAL 1)
    message(FATAL_ERROR "DMODEM_GUI_WINPORT: set one architecture in "
      "CMAKE_OSX_ARCHITECTURES (arm64 or x86_64), not \"${CMAKE_OSX_ARCHITECTURES}\"")
  endif()
  set(_winport_arch "${CMAKE_OSX_ARCHITECTURES}")
endif()
if(_winport_arch MATCHES "^(arm64|aarch64)$")
  set(_arch_linux aarch64)
  set(_arch_apple arm64)
else()
  set(_arch_linux x86_64)
  set(_arch_apple x86_64)
endif()
if(MACOS9_TARGET)
  # The classic Mac OS on PowerPC (cmake/macos9.cmake)
  set(WINPORT_TARGET "${MACOS9_TARGET}")
elseif(MACOSX_LEGACY_TARGET)
  # Mac OS X 10.4 and later (cmake/macosx-legacy.cmake)
  set(WINPORT_TARGET "${MACOSX_LEGACY_TARGET}")
elseif(APPLE)
  # (the oldest macOS: CMAKE_OSX_DEPLOYMENT_TARGET, else 11)
  set(_winport_macos 11)
  if(CMAKE_OSX_DEPLOYMENT_TARGET)
    set(_winport_macos "${CMAKE_OSX_DEPLOYMENT_TARGET}")
  endif()
  set(WINPORT_TARGET "${_arch_apple}-apple-macos${_winport_macos}")
elseif(HAIKU)
  # (the Haiku toolchain file gives the triple and the sysroot)
  set(WINPORT_TARGET "${HAIKU_TRIPLE}")
else()
  set(WINPORT_TARGET "${_arch_linux}-linux-gnu")
endif()

# libwinport.a, built by the MFC Makefile into our build directory
set(WINPORT_OUT "${CMAKE_CURRENT_BINARY_DIR}/mfc")
set(WINPORT_LIB "${WINPORT_OUT}/libwinport.a")
file(GLOB _winport_deps CONFIGURE_DEPENDS
  "${CLANG_RETRO_MFC}/port/src/*" "${CLANG_RETRO_MFC}/port/include/*.h")
include(ProcessorCount)
ProcessorCount(_ncpu)
if(_ncpu EQUAL 0)
  set(_ncpu 1)
endif()
if(MACOS9_TARGET)
  # (the Makefile sets the flags of mac-sdk's C and C++ libraries itself)
  set(_winport_make_args BIN=${MACOS9_LLVM}/bin MACSDK=${MACOS9_SDK})
elseif(MACOSX_LEGACY_TARGET)
  # (the Makefile sets the flags of the 10.4 SDK and libc++ itself.
  # winhelp_file.cpp uses std::abs with no <cstdlib>: the libc++ of the
  # sysroot does not give it through <algorithm>.)
  set(_winport_make_args BIN=${MACOSX_LEGACY_LLVM}/bin
    SDK=${MACOSX_LEGACY_SDK} LIBCXX=${MACOSX_LEGACY_SYSROOT}
    CCTOOLS=${MACOSX_LEGACY_CCTOOLS}/bin/powerpc-apple-darwin8-
    "CXXFLAGS=-O2 -include cstdlib")
elseif(HAIKU)
  # (Haiku's C++ library is libstdc++, which the sysroot has)
  set(_winport_make_args STDLIB= CXX=${_winport_cxx} AR=${CMAKE_AR}
    SYSROOT=${HAIKU_SYSROOT})
else()
  set(_winport_make_args STDLIB= CXX=${_winport_cxx} AR=${CMAKE_AR})
endif()
add_custom_command(OUTPUT "${WINPORT_LIB}"
  COMMAND make -C "${CLANG_RETRO_MFC}" -j${_ncpu}
          TARGET=${WINPORT_TARGET} OUT=${WINPORT_OUT}
          ${_winport_make_args} "${WINPORT_LIB}"
  DEPENDS ${_winport_deps}
  COMMENT "Building libwinport.a (${WINPORT_TARGET})"
  VERBATIM)
add_custom_target(winport_lib DEPENDS "${WINPORT_LIB}")
add_library(winport STATIC IMPORTED GLOBAL)
set_target_properties(winport PROPERTIES IMPORTED_LOCATION "${WINPORT_LIB}")
add_dependencies(winport winport_lib)

# The resources: app.rc as C++ (res2cpp.py compiles it with llvm-rc)
set(_win "${PROJECT_SOURCE_DIR}/windows")
set(APP_RES_CPP "${CMAKE_CURRENT_BINARY_DIR}/app-res.cpp")
add_custom_command(OUTPUT "${APP_RES_CPP}"
  COMMAND ${CMAKE_COMMAND} -E env RC=${DMODEM_LLVM_RC} CXX=${_winport_cxx}
          ${Python3_EXECUTABLE} "${CLANG_RETRO_MFC}/port/tools/res2cpp.py"
          -I "${_win}/src" -I "${_win}/res" "${_win}/res/app.rc" -o "${APP_RES_CPP}"
  DEPENDS "${_win}/res/app.rc" "${_win}/res/app.manifest" "${_win}/res/dmodem.ico"
          "${_win}/src/resource.h"
  COMMENT "Converting app.rc to C++"
  VERBATIM)

include("${_win}/sources.cmake")
add_executable(dmodem-win32
  ${DMODEM_WIN_SOURCES}
  "${APP_RES_CPP}")
set_target_properties(dmodem-win32 PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_include_directories(dmodem-win32 BEFORE PRIVATE
  "${CLANG_RETRO_MFC}/port/include" "${_win}/src" "${_win}/res")
target_compile_definitions(dmodem-win32 PRIVATE DMODEM_WINPORT)
target_compile_options(dmodem-win32 PRIVATE -Wall -Wno-unused-parameter)
target_link_libraries(dmodem-win32 PRIVATE dmodemctl winport)
if(TARGET dmodemssh)
  target_link_libraries(dmodem-win32 PRIVATE dmodemssh)
  target_compile_definitions(dmodem-win32 PRIVATE DMODEM_HAVE_SSH)
endif()
# the modem built in (libdmodem_embed, DMODEM_GUI_EMBED): the dmodemd
# line starts no dmodemd (windows/src/link.cpp)
if(DMODEM_GUI_EMBED AND TARGET dmodem_embed)
  target_link_libraries(dmodem-win32 PRIVATE dmodem_embed)
  target_compile_definitions(dmodem-win32 PRIVATE DMODEM_GUI_EMBED)
endif()
if(MACOS9_TARGET)
  # (cmake/macos9.cmake links with macapp.py: the C and C++ libraries of
  # mac-sdk, and the Toolbox. The cooperative threads are in its C
  # library.)
elseif(MACOSX_LEGACY_TARGET)
  # (cmake/macosx-legacy.cmake adds port/compat/macosx, the C library
  # functions that 10.4 does not have)
  target_link_libraries(dmodem-win32 PRIVATE "-framework Cocoa" "-framework OpenGL" pthread)
  # (10.0: the frameworks that Cocoa holds, too. With the flat namespace
  # of 10.0, the linker does not find their symbols through Cocoa.)
  if(MACOSX_LEGACY_VERSION STREQUAL "10.0")
    target_link_libraries(dmodem-win32 PRIVATE "-framework AppKit"
      "-framework Foundation" "-framework ApplicationServices"
      "-framework CoreFoundation")
  endif()
elseif(APPLE)
  target_link_libraries(dmodem-win32 PRIVATE "-framework Cocoa" pthread)
elseif(HAIKU)
  # (the USB devices for Look for a modem, from the USB Kit:
  # windows/src/ports_haiku.cpp, with Haiku's headers only)
  target_sources(dmodem-win32 PRIVATE "${_win}/src/ports_haiku.cpp")
  # (libbe: the Interface Kit; libmedia: the Media Kit, for the sound of
  # clang-retro MFC (port/src/audio_haiku.cpp); libtranslation: the
  # Translation Kit, for its images; libdevice: the USB Kit; libnetwork:
  # the sockets; libbsd: dl_iterate_phdr. libroot has the rest, dlopen
  # and the threads too.)
  target_link_libraries(dmodem-win32 PRIVATE be media translation device network bsd)
  # (on Haiku, the program is dmodem: build/haiku/winport/dmodem)
  set_target_properties(dmodem-win32 PROPERTIES OUTPUT_NAME "dmodem")
else()
  target_link_libraries(dmodem-win32 PRIVATE dl pthread)
endif()

# On macOS and on Mac OS X 10.4, the app is an application bundle,
# D-Modem.app, that Finder starts:
#
#   D-Modem.app/Contents/Info.plist        (data/Info.plist.in)
#   D-Modem.app/Contents/MacOS/D-Modem     (the app)
#   D-Modem.app/Contents/MacOS/dmodemd     (DMODEM_GUI_BUNDLE_DMODEMD)
#   D-Modem.app/Contents/Resources/dmodem.icns
#
# The app finds the dmodemd next to it (windows/src/link.cpp): it uses
# it when the built-in modem is off. The Mac OS X 10.4 bundle has the
# icon of tools/icons.py with no PNG in it (dmodem-legacy.icns).
if(APPLE AND NOT MACOS9_TARGET)
  if(MACOSX_LEGACY_TARGET)
    set(_icns "${CMAKE_CURRENT_SOURCE_DIR}/data/dmodem-legacy.icns")
    set(DMODEM_BUNDLE_MIN_OS "${MACOSX_LEGACY_VERSION}.0")
  else()
    set(_icns "${CMAKE_CURRENT_SOURCE_DIR}/data/dmodem.icns")
    set(DMODEM_BUNDLE_MIN_OS "${_winport_macos}")
    if(NOT DMODEM_BUNDLE_MIN_OS MATCHES "\\.")
      set(DMODEM_BUNDLE_MIN_OS "${DMODEM_BUNDLE_MIN_OS}.0")
    endif()
  endif()
  set_source_files_properties("${_icns}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  target_sources(dmodem-win32 PRIVATE "${_icns}")
  get_filename_component(_icns_name "${_icns}" NAME)
  set_target_properties(dmodem-win32 PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/data/Info.plist.in"
    MACOSX_BUNDLE_BUNDLE_NAME "D-Modem"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.d-modem.DModem"
    MACOSX_BUNDLE_ICON_FILE "${_icns_name}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_INFO_STRING "D-Modem ${PROJECT_VERSION}"
    MACOSX_BUNDLE_COPYRIGHT "Copyright (C) 2026 D-Modem Authors. AGPL-3.0-only."
    # (the bundle's folder and its program take this name: D-Modem.app
    # and D-Modem.app/Contents/MacOS/D-Modem)
    OUTPUT_NAME "D-Modem")

  option(DMODEM_GUI_BUNDLE_DMODEMD
    "Put dmodemd of the D-Modem submodule in the app bundle (Contents/MacOS)" ON)
  if(DMODEM_GUI_BUNDLE_DMODEMD AND TARGET dmodemd)
    # (Mac OS X 10.4: dmodemd also needs the C library functions that
    # 10.4 does not have, such as clock_gettime. The app gets them from
    # libwinport.a; dmodemd, which has no libwinport.a, from their
    # source file in clang-retro MFC.)
    if(MACOSX_LEGACY_TARGET)
      target_sources(dmodemd PRIVATE "${CLANG_RETRO_MFC}/port/src/compat_macosx.cpp")
    endif()
    add_dependencies(dmodem-win32 dmodemd)
    add_custom_command(TARGET dmodem-win32 POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:dmodemd>"
              "$<TARGET_BUNDLE_CONTENT_DIR:dmodem-win32>/MacOS/dmodemd"
      COMMENT "Putting dmodemd in the app bundle"
      VERBATIM)
  endif()
  # A Mac with Apple silicon starts no program with no signature. The
  # linker signs the program, but the bundle (Info.plist, the icon and
  # dmodemd) needs its own signature: an ad-hoc one, with no identity.
  # (On Linux, for Mac OS X 10.4, there is no codesign and no need.)
  if(CMAKE_HOST_APPLE AND NOT MACOSX_LEGACY_TARGET)
    find_program(DMODEM_CODESIGN codesign)
    if(DMODEM_CODESIGN)
      # (dmodemd first: codesign signs no bundle with a program in it
      # that has no signature, and the x86_64 linker signs nothing)
      if(DMODEM_GUI_BUNDLE_DMODEMD AND TARGET dmodemd)
        add_custom_command(TARGET dmodem-win32 POST_BUILD
          COMMAND "${DMODEM_CODESIGN}" --force --sign -
                  "$<TARGET_BUNDLE_CONTENT_DIR:dmodem-win32>/MacOS/dmodemd"
          VERBATIM)
      endif()
      add_custom_command(TARGET dmodem-win32 POST_BUILD
        COMMAND "${DMODEM_CODESIGN}" --force --sign - "$<TARGET_BUNDLE_DIR:dmodem-win32>"
        COMMENT "Signing D-Modem.app (ad hoc)"
        VERBATIM)
    endif()
  endif()
endif()

# The install on Linux (cmake --install): the app, its desktop entry,
# its AppStream data and its icon. Also the firmware of the MultiTech
# MT9234MU (the licence is unknown: firmware/README.md).
if(UNIX AND NOT APPLE AND NOT HAIKU AND NOT MACOS9_TARGET)
  include(GNUInstallDirs)
  install(TARGETS dmodem-win32 RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES data/io.github.d_modem.DModem.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES data/io.github.d_modem.DModem.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
  install(FILES ${PROJECT_SOURCE_DIR}/assets/dmodem.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME io.github.d_modem.DModem.svg)
  install(FILES ${PROJECT_SOURCE_DIR}/firmware/mts_mt9234mu.fw
                ${PROJECT_SOURCE_DIR}/firmware/README.md
    DESTINATION ${CMAKE_INSTALL_DATADIR}/dmodem-gui/firmware)
  option(DMODEM_GUI_INSTALL_FIRMWARE
    "Also install mts_mt9234mu.fw (and mts_mt9234zba.fw) in /lib/firmware" OFF)
  if(DMODEM_GUI_INSTALL_FIRMWARE)
    install(FILES ${PROJECT_SOURCE_DIR}/firmware/mts_mt9234mu.fw
      DESTINATION /lib/firmware)
    install(FILES ${PROJECT_SOURCE_DIR}/firmware/mts_mt9234mu.fw
      DESTINATION /lib/firmware RENAME mts_mt9234zba.fw)
  endif()
endif()
