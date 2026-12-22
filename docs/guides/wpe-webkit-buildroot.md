# Building WPE WebKit 2.42.5 for TPN256E (NT72690) with Buildroot 2023.02.11

Status: **VERIFIED** on `50PUS7810/12` (chassis `TPN256E`, NT72690, Titan OS
`V056.010.035.001`, kernel `6.1.124-gd063554eebf5-ab6` aarch64, userspace 32-bit
armhf glibc 2.36, Mali-G52 Bifrost). This guide records the exact Buildroot
recipe, host-toolchain workarounds, patches, scripts, verification and runtime
packaging used to produce the WPE WebKit runtime deployed on the TV.

Companion: [`tools/titan-shell/`](../../tools/titan-shell/) and research note
[67 — WPE WebKit 2.42.5 bring-up](../../docs/research/67-wpe-webkit-m3-bringup-and-activity-state-bits-2026-12-21.md)
cover the runtime harness, libwpe activity-state off-by-one and gdb recipe.
No device-unique data (serial, MAC, keys, certificates) is included here.

## Result

| Item | Value |
| :--- | :--- |
| Buildroot | 2023.02.11 (`cc34b5b2` / tag `2023.02.11`) |
| WPE WebKit | 2.42.5 |
| libwpe / WPEBackend-fdo | libwpe 1.14.0 (`libwpe-1.0.so.1.8.0`) / WPEBackend-fdo 1.14.2 (`libWPEBackend-fdo-1.0.so.1.9.4`) |
| Toolchain | Buildroot internal GCC 12.3.0, glibc 2.36, armv7 hardfloat (Cortex-A9, VFPv3-D16) |
| Multimedia | GStreamer 1.22.9, WebAudio, MSE/MediaSource, MediaStream, GStreamer GL/Wayland |
| Max GLIBC symbol version | **2.36** (matches TV glibc 2.36) |
| Multimedia-on runtime tarball | `wpe-armhf-runtime-media.tar.gz`, 68,026,258 B, sha256 `7a6c7390a8c865bc9a3f8ba841a610d845d1e688f8afa159a31f081bfe7e588f` |
| `libWPEWebKit-1.0.so.3.22.5` | 84,457,988 B, sha256 `7f213b38b1efe820a99764a6d4f80b66936916667674619e4a4ed7bd8a6e4499` |
| `WPEWebProcess` / `WPENetworkProcess` | sha256 `a328a8a76568d3b6fb142259b86e5a9996390518167e0bc45e97172de0ecf713` / `e0acffafa92d5264121c619d4b867bac3d70f5473f675a303be85f1e2429e3a9` |
| `libwpe-1.0.so.1.8.0` | sha256 `b61bd43716b239a5561ce740a07878e5ecb392ee51bbe82223a95a7595684a31` |
| `libWPEBackend-fdo-1.0.so.1.9.4` | sha256 `8f1ff82018fe75b19df189d8e38842defca150f98b64f46bea868b29d7be3205` |
| EME/Thunder runtime tarball | `wpe-armhf-runtime-eme.tar.gz`, 68,582,008 B, sha256 `54c0baeb185386ca064b7b757b906484a8cc92a0d8dde1afcdbc92fa19292662` |
| `libWPEWebKit-1.0.so.3.22.5` (EME build) | 84,920,360 B, sha256 `ad7439f747e58a5c8d6dead4cf4f522d69026f5b93eeac1f5020c086634c09f9`, NEEDED `libThunder.so.0` |
| EME + HTTPS/TLS + CDMThunder runtime tarball | `wpe-armhf-runtime-eme-tls.tar.gz`, 74,720,978 B, sha256 `90f4073e0cdd9de02ff7c6b312b33ae0509b48fe679eca6cebd4a308366e4455` |
| `libWPEWebKit-1.0.so.3.22.5` (TLS + CDMThunder) | 84,920,456 B, sha256 `44183828c865151f64541c6ff847544afd012395338bda83d6303a7883654429`, NEEDED `libThunder.so.0`; TLS via `libgiognutls.so` |
| `libThunder.so.1.0.0` (OpenCDM shim) | 41,468 B, sha256 `3dc0db0f03f4b2e69657b0cd8c4b36cf95f42354e2fa9f97aed71c79d3a9049a`, SONAME `libThunder.so.0` |
| Multimedia-off reference tarball | `wpe-armhf-runtime.tar.gz`, 44,056,750 B, sha256 `aa69e16c3453513476c316ded5f2c025c53ee3a08b9b8f8b823d75c7886cba31` (first Buildroot run; `libWPEWebKit` 46.8 MB) |

The hashes above refer to the original build artifacts. Re-running the build
reproduces the library contents, though the outer `.tar.gz` hash can vary with
gzip/tar metadata and (if `br-wpe-armhf-gdb.config` is used) extra GDB
dependencies under `usr/lib` (`libgmp`, `libncurses`, `libform`, `libmenu`,
`libpanel`, `terminfo`).

Prebuilt copies of all four runtime tarballs (EME+HTTPS+CDMThunder, EME/Thunder,
media, and multimedia-off) are available as prerelease assets on the author's
fork:
<https://github.com/teepean/philips-titanos-tools/releases/tag/wpe-webkit-2.42.5-runtime-2026-12-21>
(75 MB EME+TLS tarball, 69 MB EME/Thunder tarball, 68 MB media tarball, and
44 MB multimedia-off tarball; all are under GitHub's 100 MB per-file limit).

## Requirements

- x86_64 Linux build host. Verified on Arch/CachyOS with:
  - GCC 16.2.1 (host compiler), GNU Make 4.4.1, CMake 4.5.1,
  - Python 3, Perl, standard autotools/archive tools (`tar`, `xz`, `gzip`, `bzip2`,
    `flex`, `bison`, `wget`/`curl`, `git`, `patch`, `readelf`), `patchelf` for
    the GIO TLS module RPATH (Buildroot's `output/host/bin/patchelf` or host copy),
  - Ruby 3.4 + **erb gem** (Arch moved `erb` out of the Ruby stdlib into a gem;
    the build script locates it through `Gem::Specification` / `gem contents erb`).
- Network access to GitHub (`buildroot/buildroot`) and Buildroot package mirrors
  on first build; source archives are downloaded to `buildroot-2023.02/dl/`.
- Disk: about 12 GB total (≈594 MB downloads, ≈9.9 GB build tree, ≈0.9 GB host,
  ≈0.2 GB target); around 25–45 minutes with `-j16` on a 32-core host.
- No host modification is required: all Buildroot/build-tree changes are local
  patches or scripted workarounds.

## Quick start (scripted)

From the repository root, with the WPE build directory outside the git tree
(example uses `$HOME/wpe-build`; the Buildroot checkout and output stay outside
the repo):

```sh
tools/wpe-build/build-wpe.sh -j16 --src "$HOME/wpe-build/buildroot-2023.02"
# Optional: use the GDB/gdbserver-enabled defconfig:
#   tools/wpe-build/build-wpe.sh -j16 --gdb --src "$HOME/wpe-build/buildroot-2023.02"
# Optional EME/Widevine build (after building tools/opencdm-shim with ./build.sh):
#   tools/wpe-build/build-wpe.sh -j16 --eme "$PWD/tools/opencdm-shim" \
#     --src "$HOME/wpe-build/buildroot-2023.02"
tools/wpe-build/package-runtime.sh \
  "$HOME/wpe-build/buildroot-2023.02/output/target" \
  "$HOME/wpe-build/wpe-armhf-runtime-media.tar.gz"
```

The script:
1. clones Buildroot tag `2023.02.11` if `--src` is not already a git checkout;
2. applies the `package/tar/tar.mk` patch and installs the `m4` + `wpewebkit`
   package patches into the Buildroot tree;
3. configures Buildroot from `tools/wpe-build/br-wpe-armhf.config`;
4. builds `host-gcc-initial` with host GCC-16 compatibility flags;
5. points Buildroot's `output/host/lib` `libmpfr`/`libgmp`/`libmpc` at the host
   system libraries (after backing up the originals as `*.brbak`);
6. extracts `host-ruby`, patches `common.mk`/`uncommon.mk` so Ruby finds the
   host erb gem, and then runs the full `make -j<N>` build;
7. with `--eme`, patches `package/wpewebkit/wpewebkit.mk` to enable
   `ENABLE_ENCRYPTED_MEDIA=ON -DENABLE_THUNDER=ON` and stages the shim via
   `stage-opencdm-shim.sh` after building the toolchain/sysroot.

If `--src` is omitted, the script uses `./buildroot-2023.02` in the current
working directory.

## Manual step-by-step (equivalent)

### 1. Get Buildroot 2023.02.11

Work in a build directory outside the git tree (example: `$HOME/wpe-build`) and
point `REPO` at this repository:

```sh
export REPO=/path/to/philips-titanos-tools
mkdir -p "$HOME/wpe-build" && cd "$HOME/wpe-build"
git clone --branch 2023.02.11 --depth 1 https://github.com/buildroot/buildroot.git buildroot-2023.02
```

### 2. Apply the Buildroot tree patch

`tools/wpe-build/patches/buildroot/0001-package-tar-disable-host-acl-xattrs.patch`:

```sh
patch -d buildroot-2023.02 -p1 < "$REPO/tools/wpe-build/patches/buildroot/0001-package-tar-disable-host-acl-xattrs.patch"
```

```diff
-HOST_TAR_CONF_OPTS = --without-selinux
+HOST_TAR_CONF_OPTS = --without-selinux --without-posix-acls --without-xattrs
```

`host-tar` 1.34's `xattrs.c` conflicts with the host's newer ACL/xattr headers;
disabling those features for the host tar fixes the build without affecting
target tar.

### 3. Add package patches

Copy the two patch files into the Buildroot package patch directories before
the packages are extracted:

```sh
cp "$REPO/tools/wpe-build/patches/m4/0001-config-hin-empty-nodiscard.patch" \
   buildroot-2023.02/package/m4/0003-config-hin-empty-nodiscard.patch
cp "$REPO/tools/wpe-build/patches/wpewebkit/0003-WebKitMacros-quote-cmake-vars.patch" \
   buildroot-2023.02/package/wpewebkit/0003-WebKitMacros-quote-cmake-vars.patch
```

- **host-m4 1.4.19** (`lib/config.hin`): gnulib's C23 branch defines
  `_GL_ATTRIBUTE_NODISCARD [[__nodiscard__]]`; under host GCC 16 this breaks
  `host-m4`. The patch makes the C23 branch empty, retaining the
  `warn_unused_result` fallback for older standards.
- **wpewebkit 2.42.5** (`Source/cmake/WebKitMacros.cmake`): CMake 4.x rejects
  the unquoted empty-variable expression in `_WEBKIT_TARGET_LINK_FRAMEWORK`;
  quote `${framework}`, `${_linked_into}`, and `${_target}` in the `if()`
  condition.

### 4. Configure

```sh
make -C buildroot-2023.02 BR2_DEFCONFIG="$REPO/tools/wpe-build/br-wpe-armhf.config" defconfig
cd buildroot-2023.02
```

`tools/wpe-build/br-wpe-armhf.config` is the minimal defconfig for the verified multimedia
build. It selects:

- armv7 hardfloat (Cortex-A9 / VFPv3-D16), Buildroot internal glibc toolchain,
  GCC 12.x, C++ support, no init system/BusyBox, tar rootfs;
- Mesa 3D with **swrast** Gallium driver, EGL, GLES, GBM;
- libwpe, WPEBackend-fdo, WPEWebKit 2.42.5, **multimedia**, **MediaStream**,
  and GStreamer GL/Wayland support (`BR2_PACKAGE_WPEWEBKIT_USE_GSTREAMER_GL`
  defaults to y and is emitted in the expanded `.config`);
- GStreamer 1.22.9 and base/good/bad/libav plugins pulled in by the WPE
  multimedia option; WPEWebKit's `libWPEWebKit` links `libgstgl-1.0`,
  `libgstvideo`, `libgstaudio`, `libgstapp`, `libgstallocators`,
  `libgsttranscoder`, and `libgstfft`.

Optional debug defconfig `tools/wpe-build/br-wpe-armhf-gdb.config` additionally enables
`BR2_PACKAGE_GDB`, `_GDB_SERVER`, `_GDB_DEBUGGER`, and `_GDB_TUI` (builds
`output/target/usr/bin/gdb` and `gdbserver` 11.2 for the TV; see
[`tools/titan-shell/README.md`](../../tools/titan-shell/README.md)).

WebKit sandboxing is disabled (`# BR2_PACKAGE_WPEWEBKIT_SANDBOX is not set`);
there is no bwrap/seccomp setup required on the TV. WebDriver is disabled.
`ENABLE_ENCRYPTED_MEDIA` is off in the default defconfig (EME requires
Thunder/OpenCDM; the `--eme` build in the next section turns on
`ENABLE_ENCRYPTED_MEDIA` + `ENABLE_THUNDER` against the OpenCDM shim).

### 5. Host environment for GCC 16 / CMake 4

```sh
export CMAKE_POLICY_VERSION_MINIMUM=3.5
export HOST_CFLAGS="-O2 -std=gnu17 -Wno-error=incompatible-pointer-types \
  -Wno-error=implicit-function-declaration -Wno-error=int-conversion \
  -Wno-error=return-mismatch"
export HOST_CXXFLAGS="-O2 -std=gnu++11 -Wno-error=incompatible-pointer-types \
  -Wno-error=implicit-function-declaration -Wno-error=int-conversion \
  -Wno-error=return-mismatch"
```

Why each is needed:
- `CMAKE_POLICY_VERSION_MINIMUM=3.5`: CMake 4.5 rejects old
  `cmake_minimum_required(<3.5)` in OpenJPEG (and defense-in-depth for other
  host packages).
- `HOST_CFLAGS` `-std=gnu17` + `-Wno-error=...`: host-gawk 5.2.0 emits new-GCC
  pointer/type errors, and host-gmp 6.2.1 runs a C23 `long long`/`void g(){}`
  configure test failure under GCC 16; `-std=gnu17` selects the intended C17 mode.
- `HOST_CXXFLAGS=-std=gnu++11`: host-gcc-initial's libcody rejects C++20
  `char8_t` and also rejects a strict `__cplusplus == 201103` check when built
  as gnu++17; gnu++11 selects the language level the GCC 12 libcody expects.

### 6. Stage 1: host-gcc-initial and host-library symlinks

```sh
make -j16 host-gcc-initial
```

Then replace Buildroot's host `libmpfr`/`libgmp`/`libmpc` links with the host
system libraries (so host GCC 16's `cc1` finds the newer `libmpfr` symbol
`mpfr_asinpi` instead of the older copy Buildroot installed in `output/host/lib`):

```sh
cd output/host/lib
for lib in libmpfr.so.6 libmpfr.so libgmp.so.10 libgmp.so libmpc.so.3 libmpc.so; do
  syslib="$(ldconfig -p | awk -v n="$lib" '$1==n {print $NF; exit}')"
  [ -n "$syslib" ] || syslib="/usr/lib/$lib"
  [ -e "$lib" ] && [ ! -L "$lib.brbak" ] && cp -P "$lib" "$lib.brbak"
  ln -sfn "$syslib" "$lib"
done
cd ../..
```

Originals remain as `*.brbak`; the build script does this automatically and
skips missing optional `.so` names.

### 7. Patch host-ruby for the erb gem

Buildroot's `host-ruby` 3.1.3 does not see Arch Ruby 3.4's external `erb` gem;
its Makefile `export RUBYLIB = $(PATH_SEPARATOR)` overrides the environment.
Extract first, locate the gem, and patch the generated Makefiles:

```sh
make host-ruby-extract
ERBLIB="$(ruby -e 'require "rubygems"; puts Gem::Specification.find_by_name("erb").gem_dir + "/lib"')"
RUBY_DIR=$(ls -d output/build/host-ruby-* | head -1)
for f in common.mk uncommon.mk; do
  sed -i "s|^RUBYLIB       = \$(PATH_SEPARATOR)|export RUBYLIB = \$(PATH_SEPARATOR)$ERBLIB|" \
    "$RUBY_DIR/$f"
  sed -i "s|^export RUBYLIB = .*|export RUBYLIB = \$(PATH_SEPARATOR)$ERBLIB|" \
    "$RUBY_DIR/$f"
done
```

(The second `sed` makes the script idempotent if run twice.)

### 8. Full build

```sh
make -j16
```

On a fresh configured tree, the multimedia/GL options are present from the
first configure, so `gst1-plugins-base` is built with libgstgl before WPEWebKit
is configured and no extra reconfigure step is needed. If you change options
after a build, remember that Buildroot does not invalidate package stamps:
rebuild the changed packages explicitly, e.g.:

```sh
make gst1-plugins-base-dirclean
make -j16
make wpewebkit-reconfigure -j16
```

(The first manual build used this sequence after initially building with
multimedia off.)

## Verification and packaging

`tools/wpe-build/package-runtime.sh [TARGET_DIR] [OUT_TARBALL]`:
1. scans every ELF in `output/target/` with `readelf -V` and fails if any
   GLIBC symbol version exceeds 2.36;
2. creates the runtime tarball from `lib/`, `usr/lib/`, and `usr/libexec/`
   (this includes `usr/libexec/wpe-webkit-1.0/{WPEWebProcess,WPENetworkProcess}`
   and `usr/libexec/gstreamer-1.0/gst-plugin-scanner`);
3. prints SHA-256 of the tarball and key libraries.

Example verified output:

```text
ELF files checked: 207; max GLIBC = 2.36; >2.36 count = 0
libWPEWebKit-1.0.so.3.22.5 7f213b38b1efe820a99764a6d4f80b66936916667674619e4a4ed7bd8a6e4499
WPEWebProcess              a328a8a76568d3b6fb142259b86e5a9996390518167e0bc45e97172de0ecf713
WPENetworkProcess          e0acffafa92d5264121c619d4b867bac3d70f5473f675a303be85f1e2429e3a9
```

## EME / Widevine build (third pass, `ENABLE_THUNDER=ON`)

WPE WebKit 2.42.5's WPE EME backend uses Thunder/OpenCDM. The TV has no Thunder
framework; [`tools/opencdm-shim/`](../../tools/opencdm-shim/) (PR #33) provides
a small `libThunder.so` implementing the `opencdm_*` C API on top of the stock
Widevine CE CDM (`libwvsrvapi.so` / `libwidevine_ce_cdm_shared.so`).

1. Build the shim with the same Buildroot toolchain:
   ```sh
   (cd "$REPO/tools/opencdm-shim" && ./build.sh)
   ```
   This creates `libThunder.so.1.0.0` (SONAME `libThunder.so.0`), the OpenCDM
   headers and `thunder.pc.in`. `build.sh` uses `BR=...` for the Buildroot tree;
   adjust `BR`, `HOSTBIN` and `SYSROOT` at the top if your path differs.
2. Stage the headers and library into the Buildroot sysroot and target:
   ```sh
   tools/wpe-build/stage-opencdm-shim.sh \
     "$REPO/tools/opencdm-shim" "$HOME/wpe-build/buildroot-2023.02"
   ```
   This installs `open_cdm.h`, `open_cdm_adapter.h`, `thunder.pc`,
   `libThunder.so*`, and the `libocdm.so -> libThunder.so.1.0.0` symlink
   required by `Source/cmake/FindThunder.cmake`
   (`find_library(THUNDER_LIBRARY NAMES ocdm ...)` — it does **not** search
   for `libThunder`).
3. Enable EME/Thunder in WPEWebKit. For a fresh build pass `--eme SHIM_DIR` to
   `build-wpe.sh`; for an existing tree apply the package patch and reconfigure:
   ```sh
   patch -d "$HOME/wpe-build/buildroot-2023.02" -p1 \
     < tools/wpe-build/patches/buildroot/0002-package-wpewebkit-enable-eme-thunder.patch
   # export host env from section 5, then:
   make -C "$HOME/wpe-build/buildroot-2023.02" wpewebkit-reconfigure -j16
   make -C "$HOME/wpe-build/buildroot-2023.02" wpewebkit -j16
   ```
   Verify configure found the shim and both options are ON:
   ```sh
   grep -E '^(ENABLE_ENCRYPTED_MEDIA|ENABLE_THUNDER):' \
     output/build/wpewebkit-2.42.5/CMakeCache.txt
   # ENABLE_ENCRYPTED_MEDIA:BOOL=ON
   # ENABLE_THUNDER:BOOL=ON
   grep 'Found Thunder' build-wpe-eme.log
   # -- Found Thunder: .../sysroot/usr/lib/libocdm.so
   ```
4. Check linkage and package the runtime:
   ```sh
   readelf -d output/target/usr/lib/libWPEWebKit-1.0.so.3.22.5 | grep -i thunder
   # (NEEDED) Shared library: [libThunder.so.0]
   tools/wpe-build/package-runtime.sh output/target wpe-armhf-runtime-eme.tar.gz
   ```
   The EME runtime tarball includes `usr/lib/libThunder.so.1.0.0` and its
   symlinks, and runs with the same environment as the media runtime plus the
   shim env vars (`THUNDER_SHIM_LOG`, `THUNDER_WV_STORAGE`,
   `THUNDER_WVSRV_PATH`, `THUNDER_CDM_PATH`, `THUNDER_WV_UUID`).

Verified output of the referenced EME build:

```text
Found Thunder: /.../sysroot/usr/lib/libocdm.so
ENABLE_ENCRYPTED_MEDIA:BOOL=ON
ENABLE_THUNDER:BOOL=ON
ELF files checked: 208; max GLIBC = 2.36; >2.36 count = 0
wpe-armhf-runtime-eme.tar.gz  68,582,008 B  sha256 54c0baeb185386ca064b7b757b906484a8cc92a0d8dde1afcdbc92fa19292662
libWPEWebKit-1.0.so.3.22.5    84,920,360 B  sha256 ad7439f747e58a5c8d6dead4cf4f522d69026f5b93eeac1f5020c086634c09f9
libThunder.so.1.0.0           41,468 B      sha256 3dc0db0f03f4b2e69657b0cd8c4b36cf95f42354e2fa9f97aed71c79d3a9049a
readelf -d libWPEWebKit: NEEDED Shared library: [libThunder.so.0]
undefined symbols resolved by libThunder.so: 15 opencdm_* functions (construct_session,
create_system, destruct_session, destruct_system, get_system_session,
gstreamer_session_decrypt, is_type_supported, session_close, session_id, session_load,
session_remove, session_status, session_update, system_set_server_certificate,
system_supports_server_certificate)
```

## HTTPS/TLS and CDMThunder fix (fourth rebuild, 2026-12-21)

The third-pass runtime had no TLS backend: the Buildroot config lacked
`BR2_PACKAGE_LIBSOUP_SSL`, so glib-networking was absent and libsoup could not
load any `https://` URL. Both defconfigs now include `BR2_PACKAGE_LIBSOUP_SSL=y`,
which adds glib-networking 2.70.1, GnuTLS 3.8.3, nettle 3.8.1, libunistring 1.1
and p11-kit 0.24.1 (`usr/lib/gio/modules/libgiognutls.so` plus the libraries).

TV-specific details:

- **Trust store** (`patches/buildroot/0003-package-gnutls-trust-firmware-ca-bundle.patch`):
  GnuTLS is built with
  `--with-default-trust-store-file=/mtd_apexe/board/bin/cacert.pem`, the
  firmware's read-only Mozilla CA bundle (February 2026). The runtime ships no
  p11-kit trust module or `ca-certificates` package. `build-wpe.sh` applies this
  patch as step 1b.
- **GnuTLS shadowing** (`package-runtime.sh`): the firmware has its own
  `libgnutls.so.30` in `/mtd_apexe/board/lib`, which precedes the runtime on the
  TV's library path. The packaging script runs
  `patchelf --force-rpath --set-rpath '$ORIGIN/../..'` on the GIO TLS module so
  it loads the runtime's matching GnuTLS. Host `patchelf` (or Buildroot's
  `output/host/bin/patchelf`) is needed when the module is present.
- **CDMThunder `load()` fix**
  (`patches/wpewebkit/0004-CDMThunder-check-the-load-failure-message-for-null.patch`):
  `CDMInstanceSessionThunder::sessionFailure()` passes a null message, and
  `loadSession`'s failure branch called `isEmpty()` on it. A page calling
  `createSession('persistent-license').load('x')` killed the WebProcess;
  after the fix it rejects with `NotSupportedError` and the page continues.
  This is the upstream-equivalent fix (WebKit main has the same check);
  `build-wpe.sh` copies it into `package/wpewebkit/`.
- **OpenCDM session closed with its owner**
  (`patches/wpewebkit/0005-CDMThunder-close-the-OpenCDM-session-with-its-owner.patch`):
  the session was only closed in `closeSession()`. An object destroyed without
  that call left the session open, with callbacks that still pointed at it. The
  destructor now closes it. The `wpe-armhf-runtime-eme-tls.tar.gz` build below
  already contains this patch.

Verified on the TV: the EME smoke page loaded its
licence and media directly over HTTPS and played; valid hosts load while
expired, wrong-host and self-signed test hosts are refused with
`Unacceptable TLS certificate`. The shipped-artifact pass for this section is
`wpe-armhf-runtime-eme-tls.tar.gz` (74,720,978 B, sha256
`90f4073e0cdd9de02ff7c6b312b33ae0509b48fe679eca6cebd4a308366e4455`; 226 ELFs,
max GLIBC 2.36). `libWPEWebKit-1.0.so.3.22.5` is 84,920,456 B, sha256
`44183828c865151f64541c6ff847544afd012395338bda83d6303a7883654429`;
`libgiognutls.so` has RPATH `$ORIGIN/../..`. The TLS libraries in `output/target`
are unstripped (a full `make` target-finalize would strip them).

## Runtime layout on the TV

The TV root is read-only; the runtime is extracted to
`/mtd_rwarea/apdat/titan-shell/` (or any writable path) and overlaid at runtime:

```text
titan-shell/
  usr/lib/          # WPE libs, GStreamer 1.22.9, plugins data, Mesa swrast/DRI
  usr/libexec/      # wpe-webkit-1.0/{WPEWebProcess,WPENetworkProcess},
                    # gstreamer-1.0/gst-plugin-scanner
  lib/              # target loader/glibc (from the runtime tarball)
  mali_shim/        # symlinks libEGL.so.1, libGLESv2.so.2 -> board libEGL.so/libGLESv2.so
  _mesa_unused/     # Mesa EGL/GLES moved aside for the Mali EGL path (or selected for swrast)
```

`titan-shell-render` creates a private mount namespace with
`unshare(CLONE_NEWNS)` and bind-mounts the tarball `usr/libexec`, `usr/lib`
(and `usr/share`) over the TV paths, because WPE WebKit bakes
`/usr/libexec/wpe-webkit-1.0/` and `/usr/lib/wpe-webkit-1.0/` into
`libWPEWebKit`. See `tools/titan-shell/README.md` for the exact EGL+Mali and
SHM+Mesa environment commands, the libwpe activity-state values
(`visible=1<<0`, `focused=1<<1`, `in_window=1<<2`), and the gdbserver/setns-wrap
recipe.

Runtime notes:
- `WPEWebProcess` is a tiny launcher stub that links `libWPEWebKit-1.0.so.3`;
  the real WebKit code lives in `libWPEWebKit`.
- The tarball's `/usr/lib` contains Mesa `libEGL.so.1`/`libGLESv2.so.2` and its
  swrast DRI driver. For TV Mali EGL, keep `mali_shim` (or `/mtd_apexe/board/lib`)
  ahead of the tarball `/usr/lib` in `LD_LIBRARY_PATH`; board `libEGL.so` has
  SONAME `libEGL.so`, not `libEGL.so.1`.
- Set `GST_REGISTRY=/tmp/gst-registry.bin` or a writable cache if the default
  plugin registry path is not writable; GStreamer plugins live in
  `usr/lib/gstreamer-1.0/` and the scanner in `usr/libexec/gstreamer-1.0/`.
- Buildroot defaults (`BR2_STRIP_strip=y`) did not remove symbols from the
  WPE/GDB files in this tree (`file` reports "not stripped"), which is useful
  for `gdb`; the 68 MB media tarball is the unstripped runtime used for M3.3
  debugging.

## Host/build troubleshooting

| Symptom | Fix |
| :--- | :--- |
| `host-tar` xattrs/ACL compile errors | patched `package/tar/tar.mk` (`--without-posix-acls --without-xattrs`) |
| `host-m4` `[[nodiscard]]` / `gl_list_nx_add_after` errors | m4 `config.hin` patch, `-std=gnu17` flags |
| `host-gawk` pointer/type errors | `HOST_CFLAGS` `-Wno-error=...` |
| `host-gmp` configure fails long-long test | `HOST_CFLAGS` `-std=gnu17` |
| `host-gcc-initial` libcody `char8_t` / `__cplusplus` error | `HOST_CXXFLAGS=-std=gnu++11` |
| OpenJPEG / CMake policy < 3.5 errors | `CMAKE_POLICY_VERSION_MINIMUM=3.5` |
| `host-ruby`: cannot load such file `erb` | patch `common.mk`/`uncommon.mk` `RUBYLIB` with host erb gem lib |
| host Ruby gem/rbs build fails with `mpfr_asinpi` | symlink `output/host/lib/libmpfr.so*` to host system libs |
| `WebKitMacros.cmake` CMake if() parse error | quoted-variable WPE patch |
| `gst/gl/gstglconfig.h: No such file` after enabling GL on an old tree | rebuild `gst1-plugins-base` (`gst1-plugins-base-dirclean`) and `wpewebkit-reconfigure`; ensure `BR2_PACKAGE_GST1_PLUGINS_BASE_LIB_OPENGL` + GLES2/EGL/Wayland selected |

## Future build variants

- **EME / Widevine + HTTPS**: implemented by the third/fourth passes above —
  `ENABLE_ENCRYPTED_MEDIA=ON -DENABLE_THUNDER=ON` linked against the OpenCDM
  shim over the stock Widevine CDM (no Thunder framework is shipped on TV);
  design details in
  [`docs/research/69-m4-opencdm-shim-design-2026-12-21.md`](../research/69-m4-opencdm-shim-design-2026-12-21.md).
- **Panfrost**: Mesa 22.3.4 supports the TV's Mali-G52 r1 (`BR2_PACKAGE_MESA3D_GALLIUM_DRIVER_PANFROST=y`
  plus the kernel-side work discussed in
  [`docs/research/70-panfrost-option-research-2026-12-21.md`](../research/70-panfrost-option-research-2026-12-21.md)).
- **Binary distribution**: `.gitignore` ignores `*.gz`; the 68 MB
  `wpe-armhf-runtime-media.tar.gz` is under GitHub's 100 MB per-file limit and
  is uploaded as a GitHub release asset rather than committed to git (no
  `THIRD_PARTY_NOTICES.md` entry needed for a release asset; add one if you
  choose to `git add -f` the tarball into the tree).
