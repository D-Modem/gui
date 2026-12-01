# libssh on mbedTLS, both static, built from their release tarballs
# (checked by hash), as the target dmodem_libssh. The tarballs are
# downloaded while configuring, with retries.
include(FetchContent)
include(ExternalProject)

set(DMODEM_MBEDTLS_URL https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.7/mbedtls-3.6.7.tar.bz2)
set(DMODEM_MBEDTLS_SHA256 a7e8bcbec0e6f761b4af24f25677626b35f762f68eef79c08677a363212d11f6)
set(DMODEM_LIBSSH_URL https://www.libssh.org/files/0.11/libssh-0.11.3.tar.xz)
set(DMODEM_LIBSSH_SHA256 7d8a1361bb094ec3f511964e78a5a4dba689b5986e112afabe4f4d0d6c6125c3)

set(_prefix ${CMAKE_BINARY_DIR}/dmodem-libssh)

# DMODEM_DOWNLOAD_CACHE (a CMake variable or an environment variable): a
# directory that keeps the downloaded tarballs. CI keeps it with
# actions/cache, so that a build does not download them each time.
if(NOT DEFINED DMODEM_DOWNLOAD_CACHE AND DEFINED ENV{DMODEM_DOWNLOAD_CACHE})
  file(TO_CMAKE_PATH "$ENV{DMODEM_DOWNLOAD_CACHE}" DMODEM_DOWNLOAD_CACHE)
endif()

# Summary: Download URL to FILE while configuring and check its SHA-256.
# Try again after 5, 10, 20 and 40 s when the download fails: GitHub's
# release-asset server sometimes sends an error (HTTP 618) for a short
# time. If DMODEM_DOWNLOAD_CACHE has the file with the correct SHA-256,
# copy it and do not download; keep a new download there.
# ExternalProject then unpacks the local file.
function(dmodem_ssh_download url file sha256)
  if(EXISTS ${file})
    file(SHA256 ${file} _have)
    if(_have STREQUAL sha256)
      return()
    endif()
  endif()
  set(_cached "")
  if(DMODEM_DOWNLOAD_CACHE)
    get_filename_component(_name ${file} NAME)
    set(_cached ${DMODEM_DOWNLOAD_CACHE}/${_name})
    if(EXISTS ${_cached})
      file(SHA256 ${_cached} _have)
      if(_have STREQUAL sha256)
        message(STATUS "download: ${_name} from ${DMODEM_DOWNLOAD_CACHE}")
        configure_file(${_cached} ${file} COPYONLY)
        return()
      endif()
    endif()
  endif()
  set(_wait 5)
  foreach(_try RANGE 1 5)
    # (no EXPECTED_HASH: with it, a failed download is a CMake error that
    # fails the configure step, even after a later attempt passes)
    file(DOWNLOAD ${url} ${file} STATUS _st TLS_VERIFY ON)
    list(GET _st 0 _code)
    if(_code EQUAL 0)
      file(SHA256 ${file} _have)
      if(NOT _have STREQUAL sha256)
        set(_code 1)
        set(_st "1;SHA-256 ${_have}, not ${sha256}")
      endif()
    endif()
    if(_code EQUAL 0)
      if(_cached)
        configure_file(${file} ${_cached} COPYONLY)
      endif()
      return()
    endif()
    file(REMOVE ${file})
    if(_try LESS 5)
      message(STATUS "download: ${url} failed (${_st}), "
        "attempt ${_try} of 5, next attempt in ${_wait} s")
      execute_process(COMMAND ${CMAKE_COMMAND} -E sleep ${_wait})
      math(EXPR _wait "${_wait} * 2")
    endif()
  endforeach()
  message(FATAL_ERROR "download: can't fetch ${url}: ${_st}")
endfunction()

get_filename_component(_mbed_name ${DMODEM_MBEDTLS_URL} NAME)
get_filename_component(_ssh_name ${DMODEM_LIBSSH_URL} NAME)
set(_mbed_tar ${CMAKE_BINARY_DIR}/_deps/${_mbed_name})
set(_ssh_tar ${CMAKE_BINARY_DIR}/_deps/${_ssh_name})
dmodem_ssh_download(${DMODEM_MBEDTLS_URL} ${_mbed_tar} ${DMODEM_MBEDTLS_SHA256})
dmodem_ssh_download(${DMODEM_LIBSSH_URL} ${_ssh_tar} ${DMODEM_LIBSSH_SHA256})
set(_args
  -DCMAKE_BUILD_TYPE=Release
  -DCMAKE_INSTALL_PREFIX=${_prefix}
  -DCMAKE_INSTALL_LIBDIR=lib
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON
  -DCMAKE_MSVC_RUNTIME_LIBRARY=${CMAKE_MSVC_RUNTIME_LIBRARY}
  -DCMAKE_OSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}
  -DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}
  -DCMAKE_OSX_SYSROOT=${CMAKE_OSX_SYSROOT})
# (a toolchain file names the compiler itself)
if(CMAKE_TOOLCHAIN_FILE)
  list(APPEND _args -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE})
else()
  list(APPEND _args -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER})
endif()
# (cmake/clang-retro.cmake)
if(CLANG_RETRO)
  list(APPEND _args -DCLANG_RETRO=${CLANG_RETRO} -DCLANG_RETRO_CONFIG=${CLANG_RETRO_CONFIG})
endif()
# (cmake/macosx-legacy.cmake)
if(MACOSX_LEGACY_TARGET)
  foreach(_v MACOSX_LEGACY_ARCH MACOSX_LEGACY_LLVM MACOSX_LEGACY_SYSROOT
      MACOSX_LEGACY_CCTOOLS MACOSX_LEGACY_VERSION CLANG_RETRO_MFC)
    list(APPEND _args -D${_v}=${${_v}})
  endforeach()
endif()
# (cmake/haiku.cmake: D-Modem's Haiku toolchain file)
if(HAIKU_SYSROOT)
  list(APPEND _args -DHAIKU_SYSROOT=${HAIKU_SYSROOT} -DHAIKU_TRIPLE=${HAIKU_TRIPLE})
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  list(APPEND _args -DCMAKE_SYSTEM_NAME=iOS)
endif()
if(ANDROID)
  list(APPEND _args -DANDROID_ABI=${ANDROID_ABI} -DANDROID_PLATFORM=${ANDROID_PLATFORM})
endif()
if(CMAKE_MAKE_PROGRAM)
  list(APPEND _args -DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM})
endif()
string(REPLACE ";" "|" _archs "${CMAKE_OSX_ARCHITECTURES}")
list(TRANSFORM _args REPLACE "^-DCMAKE_OSX_ARCHITECTURES=.*" "-DCMAKE_OSX_ARCHITECTURES=${_archs}")

if(WIN32)
  set(_mbed_libs mbedcrypto.lib mbedx509.lib mbedtls.lib everest.lib p256m.lib)
  set(_ssh_lib ssh.lib)
  if(MINGW)
    set(_mbed_libs libmbedcrypto.a libmbedx509.a libmbedtls.a libeverest.a libp256m.a)
    set(_ssh_lib libssh.a)
  endif()
else()
  set(_mbed_libs libmbedcrypto.a libmbedx509.a libmbedtls.a libeverest.a libp256m.a)
  set(_ssh_lib libssh.a)
endif()
list(TRANSFORM _mbed_libs PREPEND ${_prefix}/lib/ OUTPUT_VARIABLE _mbed_paths)

ExternalProject_Add(dmodem_mbedtls
  URL ${_mbed_tar}
  URL_HASH SHA256=${DMODEM_MBEDTLS_SHA256}
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/PatchMbedtls.cmake
  LIST_SEPARATOR |
  CMAKE_ARGS ${_args} -DENABLE_TESTING=OFF -DENABLE_PROGRAMS=OFF
             -DUSE_SHARED_MBEDTLS_LIBRARY=OFF -DMBEDTLS_FATAL_WARNINGS=OFF
  BUILD_BYPRODUCTS ${_mbed_paths})

# libssh's sha1() and sha256() renamed: libre (in the modem built in,
# DMODEM_GUI_EMBED) has functions of the same names
set(_ssh_args)
set(_ssh_cflags "-Dsha1=dmodem_ssh_sha1 -Dsha256=dmodem_ssh_sha256")
# (Bionic has no S_IWRITE, the old name libssh uses)
if(ANDROID)
  string(APPEND _ssh_cflags " -DS_IWRITE=S_IWUSR")
endif()
# clang-retro (cmake/clang-retro.cmake): its clang, newer than MinGW's
# GCC, makes an error of src/threads/mbedtls.c's casts of libssh's mutex
# callbacks.  With picolibc (the Windows 95 build): strdup and
# explicit_bzero need _DEFAULT_SOURCE, and strerror_s needs
# __STDC_WANT_LIB_EXT1__; it has no <direct.h> (picolibc/direct.h here);
# its <io.h> and <termios.h> are not those that libssh expects on
# Windows, and its <arpa/inet.h> conflicts with <winsock2.h>, so libssh
# uses none of them.
if(CLANG_RETRO)
  string(APPEND _ssh_cflags " -Wno-error=incompatible-function-pointer-types")
  if(CLANG_RETRO_CONFIG MATCHES "picolibc")
    string(APPEND _ssh_cflags " -D_DEFAULT_SOURCE -D__STDC_WANT_LIB_EXT1__=1 -I${CMAKE_CURRENT_LIST_DIR}/picolibc")
    list(APPEND _ssh_args -DHAVE_ARPA_INET_H= -DHAVE_IO_H= -DHAVE_TERMIOS_H=)
  endif()
endif()
# (Haiku: getaddrinfo is in libnetwork, which libssh's check does not
# link with)
if(HAIKU)
  list(APPEND _ssh_args -DHAVE_GETADDRINFO=1)
endif()
list(APPEND _ssh_args "-DCMAKE_C_FLAGS=${_ssh_cflags}")

# (WITH_SERVER: libssh runs a client's callbacks for the channels the
# server opens, the forwarded agent's, only when it's built with it)
ExternalProject_Add(dmodem_libssh_build
  URL ${_ssh_tar}
  URL_HASH SHA256=${DMODEM_LIBSSH_SHA256}
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  DEPENDS dmodem_mbedtls
  PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/PatchLibssh.cmake
  LIST_SEPARATOR |
  CMAKE_ARGS ${_args} ${_ssh_args} -DBUILD_SHARED_LIBS=OFF
             -DWITH_MBEDTLS=ON -DMBEDTLS_ROOT_DIR=${_prefix}
             -DCMAKE_PREFIX_PATH=${_prefix} -DCMAKE_FIND_ROOT_PATH=${_prefix}
             -DWITH_ZLIB=OFF -DWITH_GSSAPI=OFF -DWITH_SERVER=ON
             -DWITH_EXAMPLES=OFF -DUNIT_TESTING=OFF -DCLIENT_TESTING=OFF
             -DWITH_NACL=OFF -DWITH_SYMBOL_VERSIONING=OFF
  BUILD_BYPRODUCTS ${_prefix}/lib/${_ssh_lib})

file(MAKE_DIRECTORY ${_prefix}/include)
add_library(dmodem_libssh INTERFACE)
add_dependencies(dmodem_libssh dmodem_libssh_build)
target_include_directories(dmodem_libssh INTERFACE ${_prefix}/include)
target_compile_definitions(dmodem_libssh INTERFACE LIBSSH_STATIC=1)
target_link_libraries(dmodem_libssh INTERFACE ${_prefix}/lib/${_ssh_lib} ${_mbed_paths})
if(WIN32)
  target_link_libraries(dmodem_libssh INTERFACE ws2_32 iphlpapi bcrypt shell32 advapi32)
  # (MinGW's libssh locks with winpthreads; clang-retro's sysroots have
  # none, and there libssh locks with Win32's own)
  if(MINGW AND NOT CLANG_RETRO)
    target_link_libraries(dmodem_libssh INTERFACE pthread)
  endif()
elseif(UNIX)
  find_package(Threads REQUIRED)
  target_link_libraries(dmodem_libssh INTERFACE Threads::Threads)
endif()
