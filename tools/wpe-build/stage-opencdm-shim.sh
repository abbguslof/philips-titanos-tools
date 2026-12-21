#!/usr/bin/env bash
# Install the prebuilt OpenCDM/Thunder shim (tools/opencdm-shim) into a
# Buildroot tree's staging sysroot and target before configuring WPEWebKit.
#
# Usage: stage-opencdm-shim.sh SHIM_DIR [BUILDROOT_DIR]
# SHIM_DIR must contain open_cdm.h, open_cdm_adapter.h, thunder.pc.in and
# libThunder.so.1.0.0 (built by tools/opencdm-shim/build.sh).
set -euo pipefail

SHIM="${1:?usage: stage-opencdm-shim.sh SHIM_DIR [BUILDROOT_DIR]}"
BR="${2:-$PWD/buildroot-2023.02}"
[ -d "$BR/output/host" ] || { echo "No Buildroot host tree at $BR" >&2; exit 1; }
[ -f "$SHIM/libThunder.so.1.0.0" ] || { echo "Missing $SHIM/libThunder.so.1.0.0" >&2; exit 1; }
[ -f "$SHIM/open_cdm.h" ] && [ -f "$SHIM/open_cdm_adapter.h" ] || {
    echo "Missing open_cdm.h/open_cdm_adapter.h in $SHIM" >&2; exit 1; }

SYSROOT="$(ls -d "$BR"/output/host/*/sysroot 2>/dev/null | head -1)"
[ -n "$SYSROOT" ] || { echo "No Buildroot sysroot under $BR/output/host" >&2; exit 1; }
TARGET="$BR/output/target"

for d in "$SYSROOT" "$TARGET"; do
    install -d "$d/usr/include" "$d/usr/lib" "$d/usr/lib/pkgconfig"
    install -m 0644 "$SHIM/open_cdm.h" "$SHIM/open_cdm_adapter.h" "$d/usr/include/"
    install -m 0755 "$SHIM/libThunder.so.1.0.0" "$d/usr/lib/"
    ln -sfn libThunder.so.1.0.0 "$d/usr/lib/libThunder.so.0"
    ln -sfn libThunder.so.0     "$d/usr/lib/libThunder.so"
    # FindThunder.cmake does find_library(NAMES ocdm), not thunder.
    ln -sfn libThunder.so.1.0.0 "$d/usr/lib/libocdm.so"
done

if [ -f "$SHIM/thunder.pc.in" ]; then
    sed 's|@PREFIX@|/usr|g' "$SHIM/thunder.pc.in" > "$SYSROOT/usr/lib/pkgconfig/thunder.pc"
    sed 's|@PREFIX@|/usr|g' "$SHIM/thunder.pc.in" > "$TARGET/usr/lib/pkgconfig/thunder.pc"
fi
echo "Staged OpenCDM/Thunder shim in:"
echo "  sysroot: $SYSROOT/usr/{include,lib}"
echo "  target : $TARGET/usr/{include,lib}"
