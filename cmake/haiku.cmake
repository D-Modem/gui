# haiku.cmake - the toolchain file for the app on Haiku (x86_64), built
# on Linux with Clang and lld. It is the toolchain file of D-Modem
# (external/D-Modem/platforms/haiku/haiku.cmake), which the modem in the
# app uses too.
#
#   python3 external/D-Modem/platforms/haiku/haiku_sysroot.py haiku-sysroot
#   cmake -S . -B build/haiku -G Ninja -DCMAKE_BUILD_TYPE=Release \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/haiku.cmake -DHAIKU_SYSROOT=$PWD/haiku-sysroot \
#         -DDMODEM_GUI_WINPORT=ON -DCLANG_RETRO_MFC=/path/to/mfc
#
# Refer to docs/haiku.md.
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/../external/D-Modem/platforms/haiku/haiku.cmake")
  message(FATAL_ERROR "cmake/haiku.cmake: no external/D-Modem (git submodule update --init)")
endif()
# (the roots that a project gives, as libssh's build gets the prefix of
# mbedTLS, stay with the sysroot, which D-Modem's file sets)
set(_dmodem_find_roots ${CMAKE_FIND_ROOT_PATH})
include("${CMAKE_CURRENT_LIST_DIR}/../external/D-Modem/platforms/haiku/haiku.cmake")
list(APPEND CMAKE_FIND_ROOT_PATH ${_dmodem_find_roots})
list(REMOVE_DUPLICATES CMAKE_FIND_ROOT_PATH)
