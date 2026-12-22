# `wpe-build` — Buildroot recipe for WPE WebKit 2.42.5 on TPN256E

Build scripts, defconfigs and host-workaround patches for the verifiable
armhf WPE WebKit 2.42.5 runtime (glibc 2.36, GCC 12.3, GStreamer 1.22.9).

Full guide: [`docs/guides/wpe-webkit-buildroot.md`](../../docs/guides/wpe-webkit-buildroot.md).

Quick start from the repo root:

```sh
tools/wpe-build/build-wpe.sh -j16 --src "$HOME/wpe-build/buildroot-2023.02"
# optional GDB/gdbserver defconfig:
# tools/wpe-build/build-wpe.sh -j16 --gdb --src "$HOME/wpe-build/buildroot-2023.02"
# optional EME/Widevine (stage a prebuilt tools/opencdm-shim directory):
# tools/wpe-build/build-wpe.sh -j16 --eme /path/to/tools/opencdm-shim \
#   --src "$HOME/wpe-build/buildroot-2023.02"
tools/wpe-build/package-runtime.sh \
  "$HOME/wpe-build/buildroot-2023.02/output/target" \
  "$HOME/wpe-build/wpe-armhf-runtime-media.tar.gz"
```

Files:

- `build-wpe.sh` — clone/configure/patch/build Buildroot and WPE WebKit.
- `package-runtime.sh` — verify max GLIBC ≤ 2.36 and create the runtime tarball.
- `br-wpe-armhf.config` — verified multimedia + GStreamer GL defconfig
  (includes FFmpeg NEON and GStreamer H.264/audio parsers for the TV video path).
- `br-wpe-armhf-gdb.config` — same plus target `gdb`/`gdbserver` 11.2.
- `stage-opencdm-shim.sh` — stage OpenCDM headers/`libThunder.so`/`libocdm.so` symlink
  into Buildroot sysroot/target for `ENABLE_THUNDER=ON`.
- `patches/buildroot/` — `package/tar/tar.mk` host ACL/xattr fix,
  `package/wpewebkit/wpewebkit.mk` EME/Thunder and ARMv7 Thumb-2 JIT patches, and
  `package/gnutls/gnutls.mk` trust-store patch.
- `patches/m4/` — host-m4 `config.hin` C23 `[[nodiscard]]` fix.
- `patches/wpewebkit/` — `WebKitMacros.cmake` CMake 4 quoted-variable fix,
  `CDMThunder.cpp` null-message fix for `MediaKeySession.load()`, closing the
  OpenCDM session when its owner is destroyed, the avdec
  direct-rendering/thread controls, run-time hole-punch sink selection
  (`WEBKIT_GST_HOLEPUNCH_SINK`), the WPEBackend-fdo-only audio extension guard
  for non-fdo libwpe backends, the `WEBKIT_PROCESS_SWAP_ON_NAVIGATION=0`
  process-swap switch for WPE, the `WEBKIT_GST_STREAM_BUFFER_MB` stream buffer
  size, compressed video for a hole-punch sink that contains the decoder
  when playbin3 is used (MSE), and the natural size taken from that sink's caps.

HTTPS: both defconfigs set `BR2_PACKAGE_LIBSOUP_SSL=y`, which adds
glib-networking, GnuTLS, nettle, libunistring and p11-kit. Without it WPE
loads no `https://` URL at all. Two TV-specific points:

- GnuTLS trusts `/mtd_apexe/board/bin/cacert.pem`, the Mozilla bundle on
  the firmware's read-only partition (`patches/buildroot/0003`). The
  runtime ships no p11-kit trust module and no ca-certificates package.
- `package-runtime.sh` gives the GIO TLS module an RPATH to the runtime's
  own `usr/lib`, because the firmware's `/mtd_apexe/board/lib` holds a
  different `libgnutls.so.30` and comes first on the TV's library path.
