# 67 — WPE WebKit 2.42.5 bring-up on TPN256E: first frame, libwpe activity-state off-by-one, and a setns-wrap gdb recipe for mount-namespaced inferiors

Date: 2026-12-21
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS,
kernel `6.1.124-gd063554eebf5-ab6`, userspace 32-bit armhf glibc 2.36
(`libstdc++ GLIBCXX_3.4.30`), GPU Mali-G52 Bifrost `r47p0-01eac0`. All findings
are from the author's own unit under authorized research. No keys, certificates,
or device identifiers are reproduced here (ADR 0001/0004/0007).

Status: **VERIFIED** on the author's unit. WPE WebKit 2.42.5 WebView delivers
its first composited frame via both the EGL path (Mali) and the SHM path
(Mesa swrast fallback). Companion tools in `tools/titan-shell/`; the
Buildroot recipe, defconfigs, host patches and prebuilt tarballs ship in the
sibling [PR #32](https://github.com/abbguslof/philips-titanos-tools/pull/32)
and its [release assets](https://github.com/teepean/philips-titanos-tools/releases/tag/wpe-webkit-2.42.5-runtime-2026-12-21).

## 1. Verdict

A full modern WebKit UI process can be instantiated alongside the stock Titan
OS on this TV with no firmware modification, no root-FS mount change, and no
kernel change. The WPE WebProcess inherits the writable overlay via
`unshare(CLONE_NEWNS) + mount(MS_BIND)` and renders through the device's own
Mali EGL driver into `wpe_fdo_egl_exported_image` buffers that the parent
process receives via a `wpe_view_backend_exportable_fdo_egl_client` callback.

The visible bring-up blocker for an entire debug cycle was a **three-bit
off-by-one** on `libwpe`'s `enum wpe_view_activity_state`, which cascades
through WKWPE::View and WebCore::ActivityState and leaves
`DrawingAreaCoordinatedGraphics::m_isPaintingSuspended` permanently `true`.
The compositor ticks at 60 Hz but every `renderLayerTree` bails before
`willRenderFrame`, so no `wl_surface.frame` request is ever sent and no frame
is ever exported. No log line is emitted on the failure path.

Scope: user-space only. CAP_SYS_ADMIN is needed for `unshare`, which we have
via the `/swdl/telnet/` persistence hook documented elsewhere in this repo.

## 2. Architecture

```
    titan-render (PID N, parent, root)
    │
    ├── unshare(CLONE_NEWNS)
    ├── mount(MS_BIND, "<pkg>/usr/libexec", "/usr/libexec", ...)
    ├── mount(MS_BIND, "<pkg>/usr/lib",     "/usr/lib",     ...)
    ├── mount(MS_BIND, "<pkg>/usr/share",   "/usr/share",   ...)
    │
    ├── dlopen libglib, libgobject, libwayland-client, libwayland-server,
    │          libEGL.so.1 (via mali_shim symlink to board libmali),
    │          libwpe-1.0.so.1, libWPEBackend-fdo-1.0.so.1,
    │          libWPEWebKit-1.0.so.3
    │
    ├── wl_display_connect(NULL)         ← stock Weston at /tmp/wayland-0
    ├── eglGetDisplay(wl_display*)       ← Mali EGL via unversioned libEGL.so
    ├── eglInitialize                    ← EGL 1.5 ARM Bifrost r47p0
    │
    ├── wpe_loader_init("libWPEBackend-fdo-1.0.so.1")
    ├── wpe_fdo_initialize_for_egl_display(egl)
    │                                     ← ImplEGL binds mali_buffer_sharing
    │                                       + zwp_linux_dmabuf_v1 globals on
    │                                       WPEBackend-fdo's PRIVATE wl_display
    │
    ├── wpe_view_backend_exportable_fdo_egl_create(client, NULL, 1280, 720)
    │                                     ← client has 5 slots, see §4
    │
    ├── wpe_view_backend_add_activity_state(
    │       wpe_view_backend_exportable_fdo_get_view_backend(exportable),
    │       WPE_VIEW_ACTIVITY_STATE_VISIBLE | _FOCUSED | _IN_WINDOW)
    │                                     ← *** off-by-one here is the M3.3
    │                                       root cause; see §5
    │
    ├── webkit_web_context_new()
    ├── webkit_web_view_backend_new(view_backend, NULL, NULL)
    ├── webkit_web_view_new_with_context(web_view_backend, context)
    ├── webkit_web_view_load_uri(view, "data:text/html,...")
    │
    └── g_main_loop_run()                 ← dispatches private compositor events

    │ (fork+exec via WebKit's ProcessLauncher)
    ▼
    WPEWebProcess (PID N+1, child, inherits mount ns + env)
    │
    ├── Loads TV board libmali.so + libEGL.so + libGLESv2.so
    ├── Loads tarball libWPEWebKit, libWPEBackend-fdo, libwpe
    ├── Connects via socketpair fd (argv[2]) to parent's private wl_display
    ├── Binds wl_compositor, wpe_bridge, wpe_dmabuf_pool_manager,
    │     mali_buffer_sharing, zwp_linux_dmabuf_v1
    ├── ThreadedCompositor thread: 60 Hz CompositingRunLoop updateTimer
    ├── renderLayerTree → EGL context current → GL draw → wl_surface.attach
    │   → wl_surface.commit → wl_callback.frame
    │
    └── Parent receives frame via its `export_fdo_egl_image` callback.
```

## 3. Buildroot-own toolchain, not Bootlin stable 2023.11

Any armhf cross-compile targeting this TV must use Buildroot's internal
`output/host/bin/arm-buildroot-linux-gnueabihf-gcc`, NOT Bootlin stable 2023.11.
Both ship GCC 12.3.0, but:

- Bootlin 2023.11 is internally linked against glibc 2.38. Binaries it produces
  reference `GLIBC_2.38` symbols that the TV's glibc 2.36 cannot resolve. They
  fail to start with `GLIBC_2.38 not found`.
- Buildroot's own cross-toolchain produces binaries with max `GLIBC_2.34`
  symbol version, safely below 2.36.

Verify every cross-compiled artifact:

```sh
strings <binary> | grep -oE 'GLIBC_[0-9.]+' | sort -V -u
```

If `GLIBC_2.35` or higher appears, don't push it.

## 4. The WPE WebKit object graph

Canonical setup order (WPE 2.42, non-GTK):

```c
wl_display *disp = wl_display_connect(NULL);
EGLDisplay egl   = eglGetDisplay((EGLNativeDisplayType) disp);
eglInitialize(egl, &major, &minor);

wpe_loader_init("libWPEBackend-fdo-1.0.so.1");
wpe_fdo_initialize_for_egl_display(egl);                 /* must return true */

struct wpe_view_backend_exportable_fdo_egl_client egl_client = {
    .export_egl_image     = NULL,
    .export_fdo_egl_image = on_fdo_egl_image,   /* modern path */
    .export_shm_buffer    = on_shm_buffer,      /* SHM fallback */
    ._wpe_reserved0       = NULL,
    ._wpe_reserved1       = NULL,
};
wpe_view_backend_exportable_fdo *exportable =
    wpe_view_backend_exportable_fdo_egl_create(&egl_client, NULL, w, h);
wpe_view_backend *vbackend =
    wpe_view_backend_exportable_fdo_get_view_backend(exportable);

wpe_view_backend_add_activity_state(vbackend,
    wpe_view_activity_state_visible    |   /* 1 << 0  — see §5 */
    wpe_view_activity_state_focused    |   /* 1 << 1 */
    wpe_view_activity_state_in_window);    /* 1 << 2 */

WebKitWebContext      *ctx      = webkit_web_context_new();
WebKitWebViewBackend  *wvb      = webkit_web_view_backend_new(vbackend, NULL, NULL);
WebKitWebView         *view     = webkit_web_view_new_with_context(wvb, ctx);
webkit_web_view_load_uri(view, test_url);

g_main_loop_run(g_main_loop_new(NULL, FALSE));
```

Two client-struct ABI traps worth calling out explicitly:

| Create function | Client struct type | Slots |
| --- | --- | --- |
| `wpe_view_backend_exportable_fdo_create` | `wpe_view_backend_exportable_fdo_client` | 5: `export_buffer_resource`, `export_dmabuf_resource`, `export_shm_buffer`, reserved0, reserved1 |
| `wpe_view_backend_exportable_fdo_egl_create` | `wpe_view_backend_exportable_fdo_egl_client` | 5: `export_egl_image`, `export_fdo_egl_image`, `export_shm_buffer`, reserved0, reserved1 |

The two structs are DIFFERENT and you must pass the one matching your create
call. A seven-slot layout that merges both (which `WPEBackend-fdo` headers do
not have) misaligns the function-pointer indices; `fdo` calls the wrong slot
on first frame export, hitting a NULL pointer. The stall described in §5 masks
this second bug because no frame is ever produced to trigger it.

## 5. Root cause: libwpe activity-state bits are one bit short of what you'd guess

### 5.1 The bug

`libwpe-1.14.0/include/wpe/view-backend.h:157–161`:

```c
enum wpe_view_activity_state {
    wpe_view_activity_state_visible   = 1 << 0,   /* 0x01 */
    wpe_view_activity_state_focused   = 1 << 1,   /* 0x02 */
    wpe_view_activity_state_in_window = 1 << 2    /* 0x04 */
};
```

The author (of this note) hand-rolled macros against the all-uppercase names
(`WPE_VIEW_ACTIVITY_STATE_VISIBLE` etc.), copied the shift amounts from an
unrelated WebKit enum that happens to start at `1 << 1`, and ended up with:

```c
#define WPE_VIEW_ACTIVITY_STATE_VISIBLE   (1U << 1)   /* WRONG — is actually libwpe's `focused` */
#define WPE_VIEW_ACTIVITY_STATE_FOCUSED   (1U << 2)   /* WRONG — is actually libwpe's `in_window` */
#define WPE_VIEW_ACTIVITY_STATE_IN_WINDOW (1U << 3)   /* WRONG — undefined bit 3 in libwpe */
```

### 5.2 How it masked itself

With these values:

1. `wpe_view_backend_add_activity_state(backend, VISIBLE|FOCUSED|IN_WINDOW)`
   actually sets libwpe bits `focused | in_window | undefined-3`.
2. libwpe's internal state was wrong, but
   `wpe_view_backend_exportable_fdo_create` and `..._egl_create` still returned
   non-NULL. `webkit_web_view_new_with_context` still built the full
   WebKitWebView graph. The M3.2 "WebView instantiates" milestone passed.
3. WKWPE::View's libwpe→WebCore translator (`WPEView.cpp:109–123`, WPE 2.42.5)
   never mapped `visible=0x1` → `WebCore::ActivityState::IsVisible` because
   bit 0 was never set.
4. On WebProcess creation, `DrawingAreaCoordinatedGraphics` constructor (WPE
   2.42, `DrawingAreaCoordinatedGraphics.cpp:59`):
   ```cpp
   m_isPaintingSuspended = !(creationParameters.activityState & IsVisible)
                         = !false
                         = true;
   ```
   Painting starts suspended.
5. `DrawingAreaCoordinatedGraphics::enterAcceleratedCompositingMode` sees the
   suspended-painting flag (`:604–605`) and calls `LayerTreeHost::pauseRendering`,
   which calls `ThreadedCompositor::suspend()`. From here the
   `CompositingRunLoop::m_isSuspended` is true and every `scheduleUpdate` is
   a no-op; `updateTimerFired` returns early at `CompositingRunLoop.cpp:175–176`.
6. The 60 Hz `m_display.updateTimer` on the compositor thread keeps firing
   (that path is independent of `m_isSuspended`), so the WebProcess's
   `eadedCompositor` thread has a lively `voluntary_ctxt_switches` counter
   (+300 per 5 s) — making it LOOK like the compositor is working.
7. Toggling `remove_activity_state(VISIBLE) + add_activity_state(VISIBLE)` in
   the UI process actually toggles libwpe's `focused` bit, which routes through
   WKWPE::View and arrives at WebPage::setActivityState as bit 0 of
   `WebCore::ActivityState` (IsFocused + WindowIsActive) — NOT IsVisible. The
   compositor is never unsuspended because IsVisible never transitions.
8. The entire WPE → WebKit → WebCore activity-state pipeline is working. The
   value just never has the bit the compositor is waiting on.

### 5.3 The three encodings

To avoid re-seeding this bug, the full chain of activity-state encodings
should be understood up front:

```
+----------------+          +----------------+          +-------------------+
| libwpe         |  translate |  WKWPE::View  |  verbatim | WebCore::        |
| wpe_view_      | --------> |  activity flag | --------> | ActivityState     |
| activity_state |          | (lowercase)   |          | (enum class)     |
| (lowercase)   |          |                |          |                   |
|                |          | WebCore bits: |          | IsFocused=1<<0    |
| visible=1<<0   | --+-->   | IsFocused    |          | WindowIsActive=1<<1|
| focused=1<<1   |   |      | WindowIsActive|          | IsVisible=1<<2    |
| in_window=1<<2 |   |      | IsInWindow   |          | IsVisibleOrOccluded|
+----------------+   |      +----------------+          | IsInWindow=1<<4   |
                     |                                   | IsVisuallyIdle=1<<5|
                     +--> focused=1<<1 maps to           | WindowIsVisible=1<<6|
                          IsFocused (bit 0) + WindowIsActive (bit 1)   |
                                                        +-------------------+
```

(Full WebCore enum in `Source/WebCore/page/ActivityState.h` of the WebKit
source tree. The lowercase/uppercase name split is a WPE-specific abstraction
and does not line up with upstream WebKit's names bit-for-bit.)

Verification trick: with any suspected mismatch, attach gdb to the
WebProcess, break on `WebKit::WebPage::setActivityState`, and read the value
being set — the `WTF::OptionSet<WebCore::ActivityState>` is passed as a
`uint32_t` in the first argument register on ARM EABI:

```
(gdb) info reg r1
r1  0x30   /* IsInWindow | IsVisuallyIdle — NO IsVisible */
```

### 5.4 Fix

```c
#define WPE_VIEW_ACTIVITY_STATE_VISIBLE   (1U << 0)
#define WPE_VIEW_ACTIVITY_STATE_FOCUSED   (1U << 1)
#define WPE_VIEW_ACTIVITY_STATE_IN_WINDOW (1U << 2)
```

Preferably, don't hand-roll: include `<wpe/view-backend.h>` for the enum and
let the compiler enforce the values. If for some reason you can't link against
libwpe at build time (e.g., pure dlopen harness), put the macros in a shared
header and assert against libwpe's enum in a separate translation unit:

```c
/* wpe_abi_check.c — compile-time ABI pinning. No link dep. */
#include <wpe/view-backend.h>
#include "activity_state_bits.h"
_Static_assert(WPE_VIEW_ACTIVITY_STATE_VISIBLE   == wpe_view_activity_state_visible,   "libwpe drift");
_Static_assert(WPE_VIEW_ACTIVITY_STATE_FOCUSED   == wpe_view_activity_state_focused,   "libwpe drift");
_Static_assert(WPE_VIEW_ACTIVITY_STATE_IN_WINDOW == wpe_view_activity_state_in_window, "libwpe drift");
```

### 5.5 After the fix

```
[FRAME 1] SHM fallback buf=0x81d7f0           /* SHM + Mesa swrast path */
[FRAME 1] fdo_egl_image: 1280 x 720           /* EGL + Mali path */
            EGLImage=0x81c200
```

VmRSS of the parent + WebProcess + NetworkProcess combined: ~55 MB on an
empty page; comfortably under the 150 MB budget set for this effort.

## 6. Debug recipe: gdb inside a mount namespace via setns-wrap

The UI process (`titan-render`) creates a private mount namespace to overlay
the WPE Buildroot output onto `/usr/libexec` etc. (the device's `/usr` is
read-only squashfs). WPEWebProcess inherits that namespace.

Attaching gdbserver (either the TV's bundled 7.12.1 at `/mtd_apexe/board/bin/gdbserver`
or a freshly cross-built gdbserver 11.2) from the TV's init mount namespace to
WPEWebProcess reliably aborts with:

```
../nat/linux-namespaces.c:1067: A problem internal to GDBserver has been detected.
ssize_t linux_mntns_readlink(pid_t, const char*, char*, size_t): Assertion `size == ret' failed.
```

gdbserver resolves the inferior's shared libs via `/proc/<pid>/root/<path>`,
which cross-traverses the mount namespace boundary. The symlink-target length
coming back does not match gdbserver's precomputed buffer size and it aborts.

### 6.1 setns-wrap

The workaround is a 20-line C helper that enters the inferior's mount
namespace, then execs the debugger. See `tools/titan-shell/setns-wrap.c`.
Build cross, push to `/swdl/telnet/`.

Native gdb 11.2 (built via Buildroot `BR2_PACKAGE_GDB=y + _DEBUGGER=y + _SERVER=y`)
plus a few missing runtime deps (`libgmp.so.10`, `libncurses.so.6`) pushed to
`/swdl/telnet/`:

```sh
# On TV, over SSH
WPE=$(pgrep WPEWebProcess | head -1)
/swdl/telnet/setns-wrap "$WPE" \
    env LD_LIBRARY_PATH=/swdl/telnet:/mtd_rwarea/apdat/titan-shell/usr/lib \
        /swdl/telnet/gdb -p "$WPE"
```

Native gdb inside the inferior's mount namespace resolves `/proc/<pid>/root/...`
consistently with its own view and does not abort.

### 6.2 Useful breakpoints for a WPE rendering stall

Set the following; attach from the live WPEWebProcess; let it run for 10–20s
to catch state transitions, then detach cleanly:

```
break WebKit::WebPage::setActivityState
break WebKit::DrawingAreaCoordinatedGraphics::activityStateDidChange
break WebKit::DrawingAreaCoordinatedGraphics::suspendPainting
break WebKit::DrawingAreaCoordinatedGraphics::resumePainting
break WebKit::ThreadedCompositor::suspend
break WebKit::ThreadedCompositor::resume
break WebKit::LayerTreeHost::pauseRendering
break WebKit::LayerTreeHost::resumeRendering
break WebKit::LayerTreeHost::commitSceneState
break WebKit::LayerTreeHost::layerFlushTimerFired
break WebKit::WebPage::freezeLayerTree
break WebKit::WebPage::unfreezeLayerTree
```

A trigger that forces a state change from the UI side is useful: periodically
call `wpe_view_backend_remove_activity_state(backend, visible)` and then
`wpe_view_backend_add_activity_state(backend, visible)` from a GLib timeout.

`WebPage::setActivityState` fires on every change. Read the first-argument
register (`$r1` on ARM EABI) and compare against WebCore's ActivityState
bits — IsVisible is `1 << 2`, i.e. `0x4`. If it's absent, the compositor will
stay suspended regardless of what else you change.

Watch out for:

- gdb's `commands N-M` range syntax silently NOT applying the body when any
  of the range entries failed (e.g., because a symbol is unresolved). Setting
  commands per-breakpoint with one `commands/end` block each is more robust.
- A stripped libWPEWebKit prevents symbol resolution for internal classes.
  Buildroot's `BR2_STRIP_strip=y` strips `output/target/`, but if your WPE
  build keeps `libWPEWebKit-1.0.so.3.22.5` unstripped (84 MB rather than
  46 MB), gdb picks up the full symbol table.

## 7. Verification on the author's unit

After the activity-state fix, over `/swdl/telnet/`-delivered binaries on
V056.010.035.001:

- `wpe_loader_init = 1`
- `wpe_fdo_initialize_for_egl_display(egl) = 1`
- `wpe_view_backend_exportable_fdo_egl_create = non-NULL`
- Full WebKit object graph instantiated with RSS ~26 MB before load,
  VmSize ~199 MB after `webkit_web_view_new_with_context`
- `load-changed`: STARTED → COMMITTED → FINISHED for `data:text/html,...` URLs
- `[FRAME 1]` delivered via `export_fdo_egl_image` on the EGL path at
  `1280 × 720` with a real `EGLImage`
- `[FRAME 1]` delivered via `export_shm_buffer` on the SHM + Mesa swrast path
  (same page, `LIBGL_ALWAYS_SOFTWARE=1`, Mesa `swrast_dri.so`)

Not verified:

- `file://` URLs. `[load-failed] err=Frame load interrupted` before COMMITTED
  on the author's unit, likely MIME-type recognition or a missing default
  policy handler; `data:` and HTTP work fine. Low-value to chase — a
  production UI serves from an HTTP endpoint or embeds via `data:`.
- Sustained-FPS behavior. `dispatch_frame_complete` is currently called inside
  the export callback; upstream `WindowViewBackend` calls it on a 60 Hz vsync
  timer. Recommend following upstream for production load.

## 8. Minimal environment

For reproducing the EGL path:

```
LD_LIBRARY_PATH=<pkg>/mali_shim:/mtd_apexe/board/lib:<pkg>/usr/lib
XDG_RUNTIME_DIR=/tmp
XDG_DATA_HOME=/share
WAYLAND_DISPLAY=wayland-0
MALI_EGL_PLATFORM=wayland
MALI_WAYLAND_ORDER=5
MALI_WAYLAND_WIDTH=1920   MALI_WAYLAND_HEIGHT=1080
MALI_FBDEV_WIDTH=1920     MALI_FBDEV_HEIGHT=1080
FRAMEBUFFER=/dev/fb0
WAYLAND_OUTPUT_SIZE=1920x1080
OPERA_EGL_SCREEN_SIZE=1920x1080
FONTCONFIG_FILE=/mtd_apexe/board/com.tpv.opera/browser_dir/Fontconfig/fonts.conf
WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1
```

`mali_shim/` is a directory holding two symlinks: `libEGL.so.1` →
`/mtd_apexe/board/lib/libEGL.so` and `libGLESv2.so.2` → ditto. Needed because
`libWPEWebKit` dlopens `libEGL.so.1` by versioned SONAME, but the TV's Mali
`libEGL.so` has no `.so.1` symlink in its own directory.

The SHM + Mesa swrast variant replaces `LD_LIBRARY_PATH` with
`<pkg>/_mesa_unused:<pkg>/usr/lib`, adds `LIBGL_ALWAYS_SOFTWARE=1` and
`LIBGL_DRIVERS_PATH=<pkg>/usr/lib/dri`, and sets `TITAN_RENDER_SHM=1` so the
harness chooses the SHM path internally.

## 9. M3.4 verification (video via GStreamer)

A VP8/WebM `<video>` tag loads and plays via the WPE GStreamer backend on this
unit. Test clip generated as `testsrc=480x270@24fps` for 8 s with
`ffmpeg -c:v libvpx` (192 video frames), served over HTTP from the host, the
same harness consumes it:

```
[load-changed] event=0 (STARTED)  frames=0
[FRAME 1] fdo_egl_image: 1280 x 720  EGLImage=0x9b5940
[load-changed] event=2 (COMMITTED)  frames=1
[load-changed] event=3 (FINISHED)  frames=6
[state] progress=1.000 is_loading=0 uri=http://<host>:8099/test.html
[done] total frames (EGL/wl/dmabuf/shm combined): 232
```

232 composited `fdo_egl_image` frames in ~18 s with the same page structure
that produces 6 frames when the `<video>` element is absent. GStreamer picks
up `/usr/lib/gstreamer-1.0/libgstplayback.so`, `libgstisomp4.so` / `libgstmatroska.so`,
`libgstvpx.so`, `libgstvideoconvertscale.so` in the bind-mounted `/usr/lib`.
The `EGL:dispatch_queue bailing out due to an error (32)` line is a known
WebProcess shutdown artifact.

### 9.1 Known codec gap: `libgstlibav.so` fails to load

```
GStreamer-WARNING: Failed to load plugin
  '<pkg>/usr/lib/gstreamer-1.0/libgstlibav.so':
  <pkg>/usr/lib/libavfilter.so.7: undefined symbol:
  av_timecode_make_smpte_tc_string2, version LIBAVUTIL_56
```

The `gst-libav` plugin in the current Buildroot WPE tarball is built against a
newer `libavutil` than the bundled `libav` libraries ship. Means **no H.264,
no H.265, no AAC decode** via the libav plugin path. VP8 and VP9 in WebM work
via `libgstvpx` (a separate plugin, not affected). A future Buildroot rebuild
that pins matching `gst-libav` + `ffmpeg` versions will close the gap.

Practical workaround for production content: encode VP8/VP9 WebM or use
MSE-fed streaming in a browser-managed container; once M4 (EME) lands,
Widevine CENC payloads typically carry H.264/H.265 which will need the libav
fix.

## 10. What comes next

- M4 (EME/CDM): WPE 2.42 ships `CDMFactoryThunder` behind
  `ENABLE_THUNDER=ON`. This TV has no Thunder, but it has a stock Widevine CDM
  16.3/16.4 TA that responds to `TEEC_InvokeCommand`. An OpenCDM shim that
  presents a Thunder-compatible API while routing opcodes to the TA is drafted
  separately.
- `gst-libav` rebuild for H.264 / H.265 / AAC coverage.

## 11. Credits

The debug cycle that located the activity-state off-by-one took three
collaborating Claude Code sessions: one owning the live hardware
(this author), one doing offline source-level review against WPE 2.42.5 and
WPEBackend-fdo 1.14.2, and one running an independent code-review pass. The
root-cause writeup, the three-encodings diagram, and the setns-wrap workaround
all emerged from the cross-session follow-ups. Credit to each.
