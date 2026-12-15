# Cross toolchain: clang + lld targeting aarch64 Linux handhelds
# (RK3566 / RK3326 / H700 running ArkOS, ROCKNIX, muOS, Knulli, JELOS...).
#
#   cmake -S . -B build-arm64 -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-clang.cmake \
#         -DRX_SYSROOT=/path/to/debian-bullseye-arm64-sysroot -DRX_TARGET_A53=ON
#
# scripts/make_sysroot.sh builds a minimal sysroot from Debian bullseye
# packages (glibc 2.31, SDL 2.0.14) so the binary runs on old firmwares.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if(NOT RX_SYSROOT)
  set(RX_SYSROOT "$ENV{RX_SYSROOT}")
endif()
if(NOT RX_SYSROOT)
  message(FATAL_ERROR "Set RX_SYSROOT (see scripts/make_sysroot.sh)")
endif()
# make the value visible to try_compile() sub-projects
set(ENV{RX_SYSROOT} "${RX_SYSROOT}")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES RX_SYSROOT)

set(CMAKE_SYSROOT ${RX_SYSROOT})
set(CMAKE_C_COMPILER clang)
set(CMAKE_C_COMPILER_TARGET aarch64-linux-gnu)
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld -Wl,--allow-shlib-undefined")
set(CMAKE_C_FLAGS_INIT "--gcc-toolchain=${RX_SYSROOT}/usr")

set(CMAKE_FIND_ROOT_PATH ${RX_SYSROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(ENV{PKG_CONFIG_SYSROOT_DIR} ${RX_SYSROOT})
set(ENV{PKG_CONFIG_LIBDIR} "${RX_SYSROOT}/usr/lib/aarch64-linux-gnu/pkgconfig:${RX_SYSROOT}/usr/share/pkgconfig")
set(ENV{PKG_CONFIG_PATH} "")
