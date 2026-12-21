# titan-shell — WPE WebKit bring-up tools for TPN256E

A set of small C programs for bringing a modern WPE WebKit 2.42.5 runtime up
on the Philips 50PUS7810/12 (TPN256E chassis, Novatek NT72690, Titan OS,
V056.010.035.001). All tools are pure C, dlopen-only, and built with a Buildroot
cross-toolchain targeting `arm-buildroot-linux-gnueabihf` with glibc 2.36.

The accompanying research note is
`docs/research/67-wpe-webkit-m3-bringup-and-activity-state-bits-2026-12-21.md`.
It documents the end-to-end bring-up including the subtle `enum
wpe_view_activity_state` off-by-one that kept the compositor suspended for an
entire debug cycle.

The Buildroot recipe, defconfigs, host patches and prebuilt tarballs these
tools consume ship in the sibling PR [`tpn256e-wpe-buildroot`](https://github.com/abbguslof/philips-titanos-tools/pull/32)
and its [runtime release](https://github.com/teepean/philips-titanos-tools/releases/tag/wpe-webkit-2.42.5-runtime-2026-12-21).

## Files

- `titan-shell-render.c` — M3.3 harness. Brings up a WPE WebView, loads a URL,
  and reports first-frame delivery via either `export_fdo_egl_image` (EGL path,
  Mali) or `export_shm_buffer` (SHM fallback, Mesa swrast). Supports both modes
  via `TITAN_RENDER_SHM=1`. It also opts the view into EME and MSE, prints the
  page's console output and title changes, and answers permission requests:
  the media-key-system request is allowed (WebKit denies it by default, which
  makes `requestMediaKeySystemAccess` reject) and every other kind is denied.
- `titan-shell.c` — M3.1 skeleton. Opens the stock Titan `BRPXY` MQ/SHM
  surfaces, wires a first batch of `feapi_*` stubs. Ground truth for the IPC
  shape; useful as a starting point for a replacement Opera-equivalent.
- `wpe-smoke.c` — M2.4 minimal: `dlopen` the WPE lib stack and call
  `wpe_loader_init`. Used to verify the Buildroot WPE tarball loads cleanly
  on the target.
- `mali-egl-probe.c` — M3.3 pre-flight: `eglGetDisplay`/`eglInitialize` against
  stock Weston. Prints EGL vendor, version, extensions. Useful to isolate Mali
  EGL questions from the WPE stack.
- `egl-shim.c` — Diagnostic `LD_PRELOAD` shim. Logs `eglInitialize`,
  `eglChooseConfig`, `eglCreateContext`, `eglCreateWindowSurface`, `eglMakeCurrent`,
  `eglSwapBuffers`, `wl_egl_window_create` with args, return, and `eglGetError`.
  Note: `libepoxy` bypasses `LD_PRELOAD` for calls it resolves itself, so this
  catches only direct-linked symbols — mostly `wl_egl_window_create`.
- `setns-wrap.c` — Tiny setns helper. Takes a PID, enters its mount namespace,
  then `execvp`s a command. Needed to run `gdb`/`gdbserver` against a WPE
  WebProcess that lives in a private mount namespace created by `titan-shell-render`'s
  own `unshare(CLONE_NEWNS)`. gdbserver 7.12 and 11.2 both crash with
  `linux_mntns_readlink` otherwise.

## Build (cross, host)

Using the Buildroot toolchain shipped with the WPE build:

```sh
CC="$BR/output/host/bin/arm-buildroot-linux-gnueabihf-gcc"
$CC -O2 -Wall -Wextra -o titan-render   titan-shell-render.c -ldl
$CC -O2 -Wall -Wextra -o titan-shell    titan-shell.c
$CC -O2 -Wall           -o wpe-smoke    wpe-smoke.c          -ldl
$CC -O2 -Wall           -o mali-egl-probe mali-egl-probe.c   -ldl
$CC -O2 -Wall -fPIC -shared -o egl-shim.so egl-shim.c        -ldl
$CC -O2 -Wall           -o setns-wrap   setns-wrap.c
```

Verify the result's max GLIBC symbol version stays ≤ TV's 2.36:

```sh
strings titan-render | grep -oE 'GLIBC_[0-9.]+' | sort -V -u
```

## Run on target

The target `/usr/libexec/wpe-webkit-1.0/` and `/usr/lib/wpe-webkit-1.0/` paths
are baked into libWPEWebKit and don't exist on the read-only squashfs. `titan-shell-render`
creates a private mount namespace via `unshare(CLONE_NEWNS)` and bind-mounts a
Buildroot WPE tarball at `/mtd_rwarea/apdat/titan-shell/usr/` over those paths.

Minimal run (EGL + Mali):

```sh
LD_LIBRARY_PATH=/mtd_rwarea/apdat/titan-shell/mali_shim:/mtd_apexe/board/lib:/mtd_rwarea/apdat/titan-shell/usr/lib \
XDG_RUNTIME_DIR=/tmp \
WAYLAND_DISPLAY=wayland-0 \
MALI_EGL_PLATFORM=wayland \
MALI_WAYLAND_WIDTH=1920 MALI_WAYLAND_HEIGHT=1080 MALI_WAYLAND_ORDER=5 \
MALI_FBDEV_WIDTH=1920 MALI_FBDEV_HEIGHT=1080 \
FRAMEBUFFER=/dev/fb0 \
WAYLAND_OUTPUT_SIZE=1920x1080 \
WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 \
/swdl/telnet/titan-render 'data:text/html,<body style="background:red">hi</body>'
```

SHM + Mesa swrast variant (useful to isolate GL vs. non-GL rendering):

```sh
LD_LIBRARY_PATH=/mtd_rwarea/apdat/titan-shell/_mesa_unused:/mtd_rwarea/apdat/titan-shell/usr/lib \
LIBGL_DRIVERS_PATH=/mtd_rwarea/apdat/titan-shell/usr/lib/dri \
LIBGL_ALWAYS_SOFTWARE=1 \
XDG_RUNTIME_DIR=/tmp XDG_DATA_HOME=/share \
WAYLAND_DISPLAY=wayland-0 \
WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 \
TITAN_RENDER_SHM=1 \
/swdl/telnet/titan-render 'data:text/html,<body style="background:red">hi</body>'
```

Both should report `[FRAME 1] ...` within a second of load commit.

## Debug recipe (gdb + setns-wrap)

Build a native gdb for the target via Buildroot (`BR2_PACKAGE_GDB=y`,
`BR2_PACKAGE_GDB_DEBUGGER=y`, `BR2_PACKAGE_GDB_SERVER=y`), push `gdb` and its
deps (`libgmp.so.10`, `libncurses.so.6`) to `/swdl/telnet/`, then:

```sh
# Pid of the WPEWebProcess (child of titan-render)
WPE=$(pgrep WPEWebProcess | head -1)
/swdl/telnet/setns-wrap $WPE \
  env LD_LIBRARY_PATH=/swdl/telnet:/mtd_rwarea/apdat/titan-shell/usr/lib \
  /swdl/telnet/gdb -p $WPE
```

Classic `gdbserver --attach :2345` + host gdb will crash with
`linux_mntns_readlink: Assertion 'size == ret' failed` because the inferior is
in a private mount namespace. `setns-wrap` sidesteps this by running gdb
*inside* the inferior's mount namespace.

## Video (M3.4) smoke

VP8/WebM plays via WPE's GStreamer backend on the multimedia-on tarball
(deployed as of this PR). Minimal recipe:

```sh
# Host side: generate a 2-second VP8 clip and serve it over HTTP
ffmpeg -y -f lavfi -i "testsrc=size=480x270:rate=24:duration=8" \
  -c:v libvpx -crf 32 -b:v 300k test.webm
python3 -m http.server --bind 0.0.0.0 8099 &
```

Point the harness at a page that pulls `test.webm` in a `<video autoplay muted
playsinline>` element and watch the frame counter climb: the static page
produces ~6 frames in 15 s, the same page with a playing VP8 video produces
~230 frames.

### Known codec gap

`libgstlibav.so` fails to load in the current tarball due to an `av_timecode_make_smpte_tc_string2` symbol mismatch between `gst-libav` and
`libavutil`. Means **no H.264 / H.265 / AAC** via the libav path. VP8 / VP9
work via `libgstvpx` which is unaffected. The sibling Buildroot recipe PR
should pin matching `gst-libav` + `ffmpeg` versions.

## Notes

- The WebKit sandbox is not available on this build (no bwrap / seccomp
  infrastructure); set `WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1` as
  WebKit's own release gate suggests.
- Buildroot's `BR2_STRIP_strip=y` strips `output/target/` but the WPE tarball
  we build happens to keep unstripped symbols, which is what makes `gdb -p`
  useful.
- Activity-state bits come from `libwpe`'s `enum wpe_view_activity_state` and
  are off-by-one from WebKit's internal `WebCore::ActivityState` — don't hand-
  roll the values. See the research note for the full chain.
