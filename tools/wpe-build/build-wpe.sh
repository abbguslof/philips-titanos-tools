#!/usr/bin/env bash
# Build WPE WebKit 2.42.5 for Philips TPN256E (NT72690, armv7 hardfloat, glibc 2.36)
# with Buildroot 2023.02.11 and the local host-toolchain workarounds.
#
# Usage:
#   ./build-wpe.sh [-j N] [--gdb] [--src DIR] [--buildroot-ref 2023.02.11]
#                  [--eme SHIM_DIR]
#
# --eme stages the prebuilt OpenCDM/Thunder shim from SHIM_DIR into the
# Buildroot sysroot/target and enables WPEWebKit ENABLE_ENCRYPTED_MEDIA +
# ENABLE_THUNDER (see tools/wpe-build/stage-opencdm-shim.sh).
#
# The default source directory is ./buildroot-2023.02 in the current directory.
# The build is intentionally staged: host-gcc-initial is built first so that the
# host/lib compiler-support library symlink workaround can be applied before
# host-ruby and the target packages are built.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
JOBS=16
SRC="$PWD/buildroot-2023.02"
BR_REF="2023.02.11"
BR_REPO="https://github.com/buildroot/buildroot.git"
DEFCONFIG="$SCRIPT_DIR/br-wpe-armhf.config"
EME_SHIM=""

while [ $# -gt 0 ]; do
    case "$1" in
        -j|--jobs) JOBS="${2:?}"; shift 2 ;;
        --src) SRC="$2"; shift 2 ;;
        --buildroot-ref) BR_REF="$2"; shift 2 ;;
        --gdb) DEFCONFIG="$SCRIPT_DIR/br-wpe-armhf-gdb.config"; shift ;;
        --eme) EME_SHIM="${2:?--eme needs the built opencdm-shim directory}"; shift 2 ;;
        -h|--help) sed -n '2,18p' "$0"; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; exit 2 ;;
    esac
done

echo "== Buildroot ref: $BR_REF; jobs=$JOBS; src=$SRC; defconfig=$(basename "$DEFCONFIG")"
if [ ! -d "$SRC/.git" ]; then
    echo "== Cloning Buildroot $BR_REF"
    mkdir -p "$(dirname "$SRC")"
    git clone --branch "$BR_REF" --depth 1 --single-branch "$BR_REPO" "$SRC"
fi

# 1. Buildroot tree patch: host-tar 1.34 xattr/acl conflict with host headers.
if ! grep -q -- '--without-posix-acls' "$SRC/package/tar/tar.mk"; then
    echo "== Patching package/tar/tar.mk"
    patch -d "$SRC" -p1 --forward < "$SCRIPT_DIR/patches/buildroot/0001-package-tar-disable-host-acl-xattrs.patch"
fi

# 1b. Buildroot tree patch: GnuTLS (pulled in by BR2_PACKAGE_LIBSOUP_SSL) must
#     trust a CA bundle that exists on the TV, or every https:// load fails.
if ! grep -q -- '/mtd_apexe/board/bin/cacert.pem' "$SRC/package/gnutls/gnutls.mk"; then
    echo "== Patching package/gnutls/gnutls.mk"
    patch -d "$SRC" -p1 --forward < "$SCRIPT_DIR/patches/buildroot/0003-package-gnutls-trust-firmware-ca-bundle.patch"
fi

if [ -n "$EME_SHIM" ]; then
    if ! grep -q -- '-DENABLE_THUNDER=ON' "$SRC/package/wpewebkit/wpewebkit.mk"; then
        echo "== Enabling ENABLE_ENCRYPTED_MEDIA + ENABLE_THUNDER for WPEWebKit"
        patch -d "$SRC" -p1 --forward < "$SCRIPT_DIR/patches/buildroot/0002-package-wpewebkit-enable-eme-thunder.patch"
    fi
fi

# 1c. Buildroot tree patch: WPEWebKit's JavaScriptCore ARMv7 JIT requires Thumb-2.
if ! grep -q -- 'TPN256E local change: JavaScriptCore only has a JIT' "$SRC/package/wpewebkit/wpewebkit.mk"; then
    echo "== Enabling Thumb-2 JIT build for WPEWebKit"
    patch -d "$SRC" -p1 --forward < "$SCRIPT_DIR/patches/buildroot/0004-package-wpewebkit-armv7-thumb2-jit.patch"
fi

# 2. Package patches applied by Buildroot during extraction.
#    - host-m4 1.4.19 gnulib config.hin: avoid C23 [[nodiscard]] under GCC 16.
#    - wpewebkit 2.42.5 WebKitMacros.cmake: quote framework variables in if().
cp -f "$SCRIPT_DIR/patches/m4/0001-config-hin-empty-nodiscard.patch" \
      "$SRC/package/m4/0003-config-hin-empty-nodiscard.patch"
cp -f "$SCRIPT_DIR/patches/wpewebkit/0003-WebKitMacros-quote-cmake-vars.patch" \
      "$SRC/package/wpewebkit/0003-WebKitMacros-quote-cmake-vars.patch"
#    - wpewebkit 2.42.5 CDMThunder.cpp: MediaKeySession.load() dereferenced a
#      null failure message (fixed the same way on WebKit main).
cp -f "$SCRIPT_DIR/patches/wpewebkit/0004-CDMThunder-check-the-load-failure-message-for-null.patch" \
      "$SRC/package/wpewebkit/0004-CDMThunder-check-the-load-failure-message-for-null.patch"
#    - wpewebkit 2.42.5 CDMThunder.cpp: close the OpenCDM session when its owner
#      is destroyed, so that no callback reaches the destroyed object.
cp -f "$SCRIPT_DIR/patches/wpewebkit/0005-CDMThunder-close-the-OpenCDM-session-with-its-owner.patch" \
      "$SRC/package/wpewebkit/0005-CDMThunder-close-the-OpenCDM-session-with-its-owner.patch"
#    - wpewebkit 2.42.5 MediaPlayerPrivateGStreamer: avoid avdec direct rendering
#      into GPU-mapped buffers and allow the video sink to be selected at run time.
cp -f "$SCRIPT_DIR/patches/wpewebkit/0006-MediaPlayerPrivateGStreamer-avdec-threads-and-direct-rendering.patch" \
      "$SRC/package/wpewebkit/0006-MediaPlayerPrivateGStreamer-avdec-threads-and-direct-rendering.patch"
cp -f "$SCRIPT_DIR/patches/wpewebkit/0007-MediaPlayerPrivateGStreamer-run-time-hole-punch-sink.patch" \
      "$SRC/package/wpewebkit/0007-MediaPlayerPrivateGStreamer-run-time-hole-punch-sink.patch"
cp -f "$SCRIPT_DIR/patches/wpewebkit/0008-WebKitAudioSink-fdo-audio-extension-only-with-the-fdo-backend.patch" \
      "$SRC/package/wpewebkit/0008-WebKitAudioSink-fdo-audio-extension-only-with-the-fdo-backend.patch"
cp -f "$SCRIPT_DIR/patches/wpewebkit/0009-WebKitWebContext-process-swap-switch-for-WPE.patch" \
      "$SRC/package/wpewebkit/0009-WebKitWebContext-process-swap-switch-for-WPE.patch"
#    - wpewebkit 2.42.5 MediaPlayerPrivateGStreamer: stream buffer size from the
#      environment, and compressed video for a hole-punch sink that takes it when
#      playbin3 is used (MSE).
cp -f "$SCRIPT_DIR/patches/wpewebkit/0010-MediaPlayerPrivateGStreamer-stream-buffer-size-from-environment.patch" \
      "$SRC/package/wpewebkit/0010-MediaPlayerPrivateGStreamer-stream-buffer-size-from-environment.patch"
cp -f "$SCRIPT_DIR/patches/wpewebkit/0011-MediaPlayerPrivateGStreamer-compressed-video-sink-with-playbin3.patch" \
      "$SRC/package/wpewebkit/0011-MediaPlayerPrivateGStreamer-compressed-video-sink-with-playbin3.patch"
#    - wpewebkit 2.42.5 MediaPlayerPrivateGStreamer: natural size from the caps
#      that reach a hole-punch sink (videoWidth/videoHeight for files).
cp -f "$SCRIPT_DIR/patches/wpewebkit/0012-MediaPlayerPrivateGStreamer-natural-size-from-hole-punch-sink-caps.patch" \
      "$SRC/package/wpewebkit/0012-MediaPlayerPrivateGStreamer-natural-size-from-hole-punch-sink-caps.patch"

# 3. Target configuration.
make -C "$SRC" BR2_DEFCONFIG="$DEFCONFIG" defconfig

# 4. Host toolchain compatibility flags (Arch/CachyOS GCC 16, CMake 4.x).
export CMAKE_POLICY_VERSION_MINIMUM=3.5
export HOST_CFLAGS="-O2 -std=gnu17 -Wno-error=incompatible-pointer-types -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=return-mismatch"
export HOST_CXXFLAGS="-O2 -std=gnu++11 -Wno-error=incompatible-pointer-types -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=return-mismatch"

echo "== Stage 1: host-gcc-initial and host dependencies"
make -C "$SRC" -j"$JOBS" host-gcc-initial

# 5. Host compiler-support libraries: Buildroot installs old libmpfr/gmp/mpc into
#    output/host/lib. Buildroot's LD_LIBRARY_PATH then shadows the host's newer
#    libmpfr needed by GCC 16 cc1 (mpfr_asinpi). Point them at the system libs.
if [ -d "$SRC/output/host/lib" ]; then
    cd "$SRC/output/host/lib"
    for lib in libmpfr.so.6 libmpfr.so libgmp.so.10 libgmp.so libmpc.so.3 libmpc.so; do
        syslib="$(ldconfig -p 2>/dev/null | awk -v n="$lib" '$1==n {print $NF; exit}' || true)"
        if [ -z "$syslib" ] && [ -e "/usr/lib/$lib" ]; then syslib="/usr/lib/$lib"; fi
        [ -n "$syslib" ] && [ -e "$syslib" ] || { echo "WARN: no system $lib"; continue; }
        if [ -e "$lib" ] && [ ! -L "$lib.brbak" ]; then cp -P "$lib" "$lib.brbak"; fi
        ln -sfn "$syslib" "$lib"
    done
    cd "$SRC"
fi

# 6. host-ruby 3.1.3: Arch Ruby 3.4 moved erb into a gem. Buildroot's Ruby
#    Makefile exports RUBYLIB=$(PATH_SEPARATOR), discarding the environment.
#    Patch common.mk/uncommon.mk after extraction to append the host erb lib.
make -C "$SRC" host-ruby-extract
RUBY_DIR="$(ls -d "$SRC"/output/build/host-ruby-* 2>/dev/null | head -1 || true)"
if [ -n "$RUBY_DIR" ]; then
    ERBLIB="$(ruby -e 'require "rubygems"; puts Gem::Specification.find_by_name("erb").gem_dir + "/lib"' 2>/dev/null || true)"
    if [ -z "$ERBLIB" ]; then
        ERBLIB="$(dirname "$(gem contents erb 2>/dev/null | grep '/lib/erb.rb$' | head -1)")"
    fi
    if [ -z "$ERBLIB" ] || [ ! -f "$ERBLIB/erb.rb" ]; then
        echo "ERROR: host erb gem not found; install/activate Ruby's erb gem" >&2; exit 1
    fi
    for mk in common.mk uncommon.mk; do
        p="$RUBY_DIR/$mk"
        [ -f "$p" ] || continue
        if grep -q '^RUBYLIB       = \$(PATH_SEPARATOR)' "$p"; then
            sed -i "s|^RUBYLIB       = \$(PATH_SEPARATOR)|export RUBYLIB = \$(PATH_SEPARATOR)$ERBLIB|" "$p"
        else
            sed -i "s|^export RUBYLIB = .*|export RUBYLIB = \$(PATH_SEPARATOR)$ERBLIB|" "$p"
        fi
    done
    echo "== host-ruby RUBYLIB -> $ERBLIB"
fi

# 7. Optional EME: build the toolchain/sysroot first, then install the prebuilt
#    OpenCDM/Thunder shim before WPEWebKit's CMake configure runs.
if [ -n "$EME_SHIM" ]; then
    echo "== Stage 1b: toolchain + staging OpenCDM/Thunder shim"
    make -C "$SRC" -j"$JOBS" toolchain
    "$SCRIPT_DIR/stage-opencdm-shim.sh" "$EME_SHIM" "$SRC"
fi

# 8. Full build (media + GStreamer GL + optional gdbserver/gdb from defconfig).
echo "== Stage 2: full Buildroot build"
make -C "$SRC" -j"$JOBS"

echo "== Done. Build target: $SRC/output/target"
echo "   Package with: $SCRIPT_DIR/package-runtime.sh '$SRC/output/target'"
