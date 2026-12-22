#!/bin/sh
# Build WPE WebKit 2.52.6 for the TPN256E from a clean Buildroot 2023.02.11.
# Usage: build.sh WORK_DIR [OPENCDM_SHIM_DIR]   (JOBS=16, DL_DIR=<download folder> optional)
# The result is WORK_DIR/out/target. Running it again continues a build that stopped.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
[ $# -ge 1 ] || { echo "usage: $0 WORK_DIR [OPENCDM_SHIM_DIR]" >&2; exit 1; }
mkdir -p "$1"; WORK=$(cd "$1" && pwd); SRC=$WORK/buildroot; OUT=$WORK/out
SHIM=${2:-}
if [ -n "$SHIM" ]; then
  SHIM=$(cd "$SHIM" && pwd); [ -f "$SHIM/libThunder.cpp" ] || { echo "no OpenCDM shim in $SHIM" >&2; exit 1; }
fi
if [ ! -f "$SRC/configs/tpn256e_wpe252_defconfig" ]; then
  [ -d "$SRC" ] || git clone --branch 2023.02.11 --depth 1 https://github.com/buildroot/buildroot.git "$SRC"
  patch -d "$SRC" -p1 < "$HERE/buildroot-2023.02.11-wpe-2.52.6.patch"
fi
# Buildroot 2023.02's host tools do not build with GCC 15+ and CMake 4 defaults.
W="-Wno-error=incompatible-pointer-types -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=return-mismatch"
export CMAKE_POLICY_VERSION_MINIMUM=3.5 HOST_CFLAGS="-O2 -std=gnu17 $W" HOST_CXXFLAGS="-O2 -std=gnu++11 $W"
set -- O="$OUT" WPEWEBKIT_OCDM_SHIM_DIR="${SHIM:-$WORK/no-shim}" WPEWEBKIT_LOCAL_PATCH_DIR="${WPE_PATCH_DIR:-$WORK/no-patches}"
[ -z "${DL_DIR:-}" ] || set -- "$@" BR2_DL_DIR="$DL_DIR"
[ -f "$OUT/.config" ] || make -C "$SRC" "$@" tpn256e_wpe252_defconfig
make -C "$SRC" "$@" -j"${JOBS:-16}"
