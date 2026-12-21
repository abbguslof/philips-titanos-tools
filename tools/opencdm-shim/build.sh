#!/bin/sh
# Cross-compile libThunder.so for TPN256E (armhf, glibc 2.36, Buildroot 2023.02.11 toolchain).
set -eu

BR=/home/teemu/sorsa/telkkari/wpe-build/buildroot-2023.02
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

$CXX -O2 -Wall -Wextra -std=c++17 -fPIC \
    -Wl,--version-script=libThunder.ver \
    -shared -o libThunder.so.1.0.0 \
    -Wl,-soname,libThunder.so.0 \
    $CFLAGS libThunder.cpp widevine_cdm.cpp $LIBS

ln -sf libThunder.so.1.0.0 libThunder.so.0
ln -sf libThunder.so.0     libThunder.so

$CXX -O2 -Wall -Wextra -std=c++17 \
    $CFLAGS -o test_shim test_shim.cpp -L. -lThunder -Wl,-rpath,./ -ldl -pthread

echo
echo '--- artifacts ---'
ls -la libThunder.so* test_shim
echo
echo '--- GLIBC/GLIBCXX symbols used ---'
strings libThunder.so.1.0.0 | grep -oE 'GLIBC[XX]*_[0-9.]+' | sort -V -u
