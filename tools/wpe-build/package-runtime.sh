#!/usr/bin/env bash
# Verify GLIBC compatibility and package the WPE runtime for the TV.
# Usage: package-runtime.sh [TARGET_DIR] [OUTPUT_TARBALL]
set -euo pipefail

TARGET="${1:-$PWD/buildroot-2023.02/output/target}"
OUT="${2:-$PWD/wpe-armhf-runtime-media.tar.gz}"

[ -d "$TARGET/usr/lib" ] || { echo "No target at $TARGET" >&2; exit 1; }

echo "== Checking max GLIBC symbol version across target ELFs (TV has 2.36)"
python3 - "$TARGET" <<'EOF'
import os, re, subprocess, sys
target = sys.argv[1]
mx = (0, 0)
bad = []
count = 0
for root, _, files in os.walk(target):
    for name in files:
        p = os.path.join(root, name)
        if not os.path.isfile(p) or os.path.islink(p):
            continue
        with open(p, 'rb') as f:
            if f.read(4) != b'\x7fELF':
                continue
        count += 1
        out = subprocess.run(['readelf', '-V', p], capture_output=True, text=True).stdout
        for a, b in re.findall(r'GLIBC_(\d+)\.(\d+)', out):
            v = (int(a), int(b))
            if v > mx:
                mx = v
            if v > (2, 36):
                bad.append((os.path.relpath(p, target), f'{a}.{b}'))
print(f'  ELF files checked: {count}; max GLIBC = {mx[0]}.{mx[1]}; >2.36 count = {len(bad)}')
if bad:
    print('  BAD:', sorted(set(bad))[:40])
    sys.exit(1)
EOF

# The firmware has its own libgnutls.so.30 in a directory that precedes this
# runtime on the TV's library path. An RPATH (searched before LD_LIBRARY_PATH,
# unlike RUNPATH) makes the GIO TLS module load the GnuTLS it was built with.
GIO_TLS="$TARGET/usr/lib/gio/modules/libgiognutls.so"
PATCHELF="$(dirname "$TARGET")/host/bin/patchelf"
[ -x "$PATCHELF" ] || PATCHELF=patchelf
if [ -f "$GIO_TLS" ]; then
    echo "== Setting RPATH on $(basename "$GIO_TLS")"
    "$PATCHELF" --force-rpath --set-rpath '$ORIGIN/../..' "$GIO_TLS"
fi

# The TV firmware has its own FFmpeg libav*.so.58 earlier on the library path.
# Keep GStreamer's libav plugin on the runtime's FFmpeg so it is not mixed with
# the firmware build.
GST_LIBAV="$TARGET/usr/lib/gstreamer-1.0/libgstlibav.so"
if [ -f "$GST_LIBAV" ]; then
    echo "== Setting RPATH on $(basename "$GST_LIBAV")"
    "$PATCHELF" --force-rpath --set-rpath '$ORIGIN/..' "$GST_LIBAV"
fi

echo "== Creating $OUT (lib, usr/lib, usr/libexec)"
tar -C "$TARGET" -czf "$OUT" lib usr/lib usr/libexec
ls -l "$OUT"
sha256sum "$OUT"
echo "== Key hashes"
sha256sum \
  "$TARGET/usr/lib/libWPEWebKit-1.0.so.3.22.5" \
  "$TARGET/usr/libexec/wpe-webkit-1.0/WPEWebProcess" \
  "$TARGET/usr/libexec/wpe-webkit-1.0/WPENetworkProcess" \
  "$TARGET/usr/lib/libwpe-1.0.so.1.8.0" \
  "$TARGET/usr/lib/libWPEBackend-fdo-1.0.so.1.9.4" \
  "$TARGET/usr/lib/libThunder.so.1.0.0" 2>/dev/null || true
