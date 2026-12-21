#!/bin/sh
# Cross-compile libocdm.so for TPN256E (armhf, glibc 2.36, Buildroot 2023.02.11
# toolchain). The SONAME is libocdm.so.0 — that's the library name WPE
# WebKit's FindThunder.cmake searches for ("NAMES ocdm"). The pkg-config
# module is still "thunder" per WPE's pkg_check_modules call.
set -eu

BR=${BR:-/home/teemu/sorsa/telkkari/wpe-build/buildroot-2023.02}
HOSTBIN=$BR/output/host/bin
SYSROOT=$BR/output/host/arm-buildroot-linux-gnueabihf/sysroot
CXX=$HOSTBIN/arm-buildroot-linux-gnueabihf-g++
PKG=$HOSTBIN/pkg-config
PKG_CONFIG_PATH=$SYSROOT/usr/lib/pkgconfig:$SYSROOT/usr/share/pkgconfig
PKG_CONFIG_SYSROOT_DIR=$SYSROOT
export PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR

CFLAGS="-I. --sysroot=$SYSROOT $($PKG --cflags gstreamer-1.0 2>/dev/null)"
LIBS="$($PKG --libs gstreamer-1.0 2>/dev/null) -ldl -pthread"

echo "CXX  = $CXX"
echo "CFLG = $CFLAGS"
echo "LIBS = $LIBS"

## WPE WebKit's Source/cmake/FindThunder.cmake looks for a library named
## `ocdm`, not `thunder` — the `thunder` identifier is the pkg-config
## module name only (the Thunder framework/service name). The actual
## OpenCDM shared object's ELF SONAME must be `libocdm.so.0`.
$CXX -O2 -Wall -Wextra -std=c++17 -fPIC \
    -Wl,--version-script=libThunder.ver \
    -shared -o libocdm.so.0.1.0 \
    -Wl,-soname,libocdm.so.0 \
    $CFLAGS libThunder.cpp widevine_cdm.cpp https_post.cpp $LIBS

ln -sf libocdm.so.0.1.0 libocdm.so.0
ln -sf libocdm.so.0     libocdm.so

$CXX -O2 -Wall -Wextra -std=c++17 \
    $CFLAGS -o test_shim test_shim.cpp -L. -locdm -Wl,-rpath,./ -ldl -pthread

echo
echo '--- artifacts ---'
ls -la libocdm.so* test_shim
echo
echo '--- GLIBC/GLIBCXX symbols used ---'
strings libocdm.so.0.1.0 | grep -oE 'GLIBC[XX]*_[0-9.]+' | sort -V -u
