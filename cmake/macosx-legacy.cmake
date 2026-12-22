# CMake toolchain file for Mac OS X 10.4 (Tiger) and later, on 32-bit
# PowerPC or 32-bit Intel, or for Mac OS X 10.0 and later on PowerPC. It builds the Windows app (winport/) over the
# Mac OS X 10.0-10.5 port of clang-retro MFC, on Linux.
#
#     cmake -S . -B build/ppc -DCMAKE_TOOLCHAIN_FILE=cmake/macosx-legacy.cmake \
#         -DMACOSX_LEGACY_ARCH=powerpc -DMACOSX_LEGACY_LLVM=/opt/llvm \
#         -DMACOSX_LEGACY_SYSROOT=/opt/clang-retro/macosx10.4 \
#         -DMACOSX_LEGACY_CCTOOLS=/opt/cctools-ppc \
#         -DCLANG_RETRO_MFC=/path/to/mfc -DDMODEM_GUI_WINPORT=ON
#
# You need these:
#   MACOSX_LEGACY_ARCH     powerpc or i386
#   MACOSX_LEGACY_LLVM     clang of clang-retro/llvm (the llvm-prebuilt
#                          release), with emulated TLS for Mac OS X 10.4
#   MACOSX_LEGACY_SYSROOT  the macosx10.4 sysroot of clang-retro/toolchain
#                          (packaging/get-toolchain.sh -s macosx10.4): libc++,
#                          the builtins, and MacOSX10.4.sdk in it
#   MACOSX_LEGACY_CCTOOLS  Apple's ld64 and ar for PowerPC
#                          (dos-sdk's scripts/build-cctools-ppc.sh)
# These are optional:
#   MACOSX_LEGACY_VERSION  the oldest Mac OS X version: 10.4 (default) or
#                          10.0 (PowerPC only). For 10.0, MACOSX_LEGACY_SYSROOT
#                          is the macosx10.0 sysroot of toolchain: libc++ for
#                          10.0, and MacOSX10.0.sdk with libc99 in it.
#   MACOSX_LEGACY_SDK      the Mac OS X SDK of that version: a sysroot of
#                          clang-retro/macosx-sdk (build-sysroot.sh 10.4).
#                          Default: MACOSX_LEGACY_SYSROOT/MacOSX<version>.sdk.
# The environment variables of the same names also set them.
set(CMAKE_SYSTEM_NAME Darwin)
set(CMAKE_SYSTEM_VERSION 8.0)

foreach(_v ARCH LLVM SYSROOT CCTOOLS)
  if(NOT MACOSX_LEGACY_${_v} AND DEFINED ENV{MACOSX_LEGACY_${_v}})
    set(MACOSX_LEGACY_${_v} "$ENV{MACOSX_LEGACY_${_v}}")
  endif()
  if(NOT MACOSX_LEGACY_${_v})
    message(FATAL_ERROR "Set MACOSX_LEGACY_${_v} (cmake/macosx-legacy.cmake)")
  endif()
  set(MACOSX_LEGACY_${_v} "${MACOSX_LEGACY_${_v}}" CACHE STRING "" FORCE)
  # (the builds that D-Modem configures with this file see them too)
  set(ENV{MACOSX_LEGACY_${_v}} "${MACOSX_LEGACY_${_v}}")
endforeach()
# (try_compile projects see these)
if(NOT MACOSX_LEGACY_VERSION AND DEFINED ENV{MACOSX_LEGACY_VERSION})
  set(MACOSX_LEGACY_VERSION "$ENV{MACOSX_LEGACY_VERSION}")
endif()
if(NOT MACOSX_LEGACY_VERSION)
  set(MACOSX_LEGACY_VERSION 10.4)
endif()
if(NOT MACOSX_LEGACY_VERSION MATCHES "^10\\.[04]$")
  message(FATAL_ERROR "MACOSX_LEGACY_VERSION is 10.0 or 10.4, not ${MACOSX_LEGACY_VERSION}")
endif()
if(MACOSX_LEGACY_VERSION STREQUAL "10.0" AND NOT MACOSX_LEGACY_ARCH STREQUAL "powerpc")
  message(FATAL_ERROR "Mac OS X 10.0 is for PowerPC only (MACOSX_LEGACY_ARCH=powerpc)")
endif()
set(MACOSX_LEGACY_VERSION "${MACOSX_LEGACY_VERSION}" CACHE STRING "" FORCE)
set(ENV{MACOSX_LEGACY_VERSION} "${MACOSX_LEGACY_VERSION}")
if(NOT MACOSX_LEGACY_SDK AND DEFINED ENV{MACOSX_LEGACY_SDK})
  set(MACOSX_LEGACY_SDK "$ENV{MACOSX_LEGACY_SDK}")
endif()
if(NOT MACOSX_LEGACY_SDK)
  set(MACOSX_LEGACY_SDK "${MACOSX_LEGACY_SYSROOT}/MacOSX${MACOSX_LEGACY_VERSION}.sdk")
endif()
if(NOT EXISTS "${MACOSX_LEGACY_SDK}/usr/lib/crt1.o")
  message(FATAL_ERROR "MACOSX_LEGACY_SDK (${MACOSX_LEGACY_SDK}) is not a Mac OS X SDK: it has no usr/lib/crt1.o")
endif()
set(MACOSX_LEGACY_SDK "${MACOSX_LEGACY_SDK}" CACHE STRING "" FORCE)
set(ENV{MACOSX_LEGACY_SDK} "${MACOSX_LEGACY_SDK}")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES
  MACOSX_LEGACY_ARCH MACOSX_LEGACY_LLVM MACOSX_LEGACY_SYSROOT MACOSX_LEGACY_CCTOOLS
  MACOSX_LEGACY_SDK MACOSX_LEGACY_VERSION)

set(CMAKE_SYSTEM_PROCESSOR ${MACOSX_LEGACY_ARCH})
set(MACOSX_LEGACY_TARGET "${MACOSX_LEGACY_ARCH}-apple-macosx${MACOSX_LEGACY_VERSION}")
set(_cct "${MACOSX_LEGACY_CCTOOLS}/bin/powerpc-apple-darwin8-")

set(CMAKE_OSX_SYSROOT "${MACOSX_LEGACY_SDK}")
set(CMAKE_OSX_DEPLOYMENT_TARGET ${MACOSX_LEGACY_VERSION})
set(CMAKE_OSX_ARCHITECTURES "")
# ld64 cannot read the symbol table that llvm-ar writes for PowerPC
set(CMAKE_AR "${_cct}ar")
set(CMAKE_RANLIB "${_cct}ranlib")
set(CMAKE_LIPO "${_cct}lipo")
set(CMAKE_INSTALL_NAME_TOOL "${_cct}install_name_tool")

# The C library functions that Mac OS X 10.4 does not have, such as
# clock_gettime: port/compat/macosx of clang-retro MFC (CLANG_RETRO_MFC),
# and cmake/macosx-legacy (the fixes of headers of the 10.4 SDK).
# libwinport.a has their code. _DARWIN_C_SOURCE: gmtime_r and the other
# POSIX functions also with -std=c99. And libc++ of the sysroot, with
# threads.
if(NOT CLANG_RETRO_MFC AND DEFINED ENV{CLANG_RETRO_MFC})
  set(CLANG_RETRO_MFC "$ENV{CLANG_RETRO_MFC}")
endif()
if(NOT CLANG_RETRO_MFC)
  message(FATAL_ERROR "Set CLANG_RETRO_MFC (cmake/macosx-legacy.cmake)")
endif()
set(ENV{CLANG_RETRO_MFC} "${CLANG_RETRO_MFC}")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES CLANG_RETRO_MFC)
# These are mandatory arguments of the compilers, with the target, not
# flags: a -DCMAKE_C_FLAGS of a project or an ExternalProject keeps them.
set(_compat -isystem ${CMAKE_CURRENT_LIST_DIR}/macosx-legacy
  -isystem ${CLANG_RETRO_MFC}/port/compat/macosx
  -DWINPORT_MACOSX_COMPAT -D_DARWIN_C_SOURCE)
set(_cxx -nostdinc++ -isystem ${MACOSX_LEGACY_SYSROOT}/include/c++/v1
  -D__STDC_FORMAT_MACROS)
set(CMAKE_C_COMPILER "${MACOSX_LEGACY_LLVM}/bin/clang"
  "--target=${MACOSX_LEGACY_TARGET}" ${_compat})
set(CMAKE_CXX_COMPILER "${MACOSX_LEGACY_LLVM}/bin/clang++"
  "--target=${MACOSX_LEGACY_TARGET}" ${_cxx} ${_compat})
set(CMAKE_OBJCXX_COMPILER ${CMAKE_CXX_COMPILER})
# The builtins of the sysroot have emulated TLS and the atomic library
# functions (__atomic_fetch_add_8 and others), which libc++ and libre need
if(MACOSX_LEGACY_ARCH STREQUAL "powerpc")
  set(_rt "${MACOSX_LEGACY_SYSROOT}/lib/darwin/libclang_rt.ppc_osx.a")
else()
  set(_rt "${MACOSX_LEGACY_SYSROOT}/lib/darwin/libclang_rt.osx.a")
endif()
set(_ld "-fuse-ld=${_cct}ld -nostdlib++ -L${MACOSX_LEGACY_SYSROOT}/lib -lc++ -lc++abi -lunwind ${_rt}")
# (10.0: libc99 of the SDK, the C99 and POSIX functions that 10.0 to 10.2
# do not have, after libc++. A flat namespace, because the frameworks of
# 10.0 do not export the symbols of the libraries that they use.)
if(MACOSX_LEGACY_VERSION STREQUAL "10.0")
  # (clang links libcc_dynamic for 10.0 to 10.3 unless its resource
  # directory has the builtins: copy MACOSX_LEGACY_SYSROOT/lib/darwin/*
  # into <resource dir>/lib/darwin)
  execute_process(COMMAND "${MACOSX_LEGACY_LLVM}/bin/clang" -print-resource-dir
    OUTPUT_VARIABLE _res OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT EXISTS "${_res}/lib/darwin/libclang_rt.ppc_osx.a")
    message(FATAL_ERROR "Mac OS X 10.0: copy ${MACOSX_LEGACY_SYSROOT}/lib/darwin/libclang_rt.ppc_osx.a into ${_res}/lib/darwin")
  endif()
  string(APPEND _ld " -L${MACOSX_LEGACY_SDK}/usr/local/lib -lc99 -lobjc -Wl,-flat_namespace")
endif()
# (a program exports no symbols of libc++: on i386, ld64 stops at a
# pointer difference to a global weak symbol, such as std::to_string's
# to __itoa::__pow10_32 in the libc++ of the sysroot, when another object
# also has that symbol)
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_ld} -Wl,-unexported_symbol,__ZNSt3__1*")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_ld}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_ld}")

list(APPEND CMAKE_FIND_ROOT_PATH "${MACOSX_LEGACY_SDK}" "${MACOSX_LEGACY_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
