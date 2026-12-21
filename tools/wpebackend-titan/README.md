# libWPEBackend-titan

A libwpe backend that makes the WPE web process draw straight to the TV's
stock Weston, the way the stock TitanOS browser does. There is no fdo nested
compositor, no EGLImage export, and no second GL pass and window in the UI
process.

Status (2026-12-21): VERIFIED on a 50PUS7810/12 (TPN256E, firmware V056.010.035.001). The host tests pass, and it has run on the TV, first hidden under the stock UI and then on the panel.

- **Setup:** hidden at order 1, muted, `tools/titan-shell/test-pages/panel-test.html` at 1920×1080. On the panel at order 7 the same page ran at 55–59 fps.
- **Frame rate:** 55–60 fps, paint+swap 12–13 ms on average and about 30 ms at most. The fdo + `present.c` path measured 27.5 fps in the same session.
- **The 10 ms sleep:** without the nodelay shim (`MALI_NODELAY=0`) it drops to 36–38 fps, so the shim does reach the web process.
- **Window:** `nvt-wlc -l` shows `WPEWebProcess_seamless`, 1920×1080, at its order from the first frame. It goes away when the harness exits.
- **Config file:** `/mtd_apexe/board/etc/wayland_seamless.xml` does not exist on this TV.
- **Media:** H.264 1080p60 hardware decode through the hole punch ran at 60 fps with none dropped. EME/MSE VP9 plays. Software-decoded 720p30 ran at 17–22 fps, against 11–12 on the fdo path.

## How it works

| libwpe call | Backend answer | Why |
|---|---|---|
| `get_native_display` / `get_platform` | `EGL_DEFAULT_DISPLAY` / 0 | WebKit then calls `eglGetDisplay(EGL_DEFAULT_DISPLAY)`; with `MALI_EGL_PLATFORM=wayland` libmali connects to Weston itself |
| target `get_native_window` | `&fbdev_window {u16 w, u16 h}` | the stock browser's `libnative_egl` passes the same; libmali gives it a private Weston window (below) |
| target `frame_rendered` | idle source → `frame_complete` on the compositing thread | `eglSwapBuffers` already waited for Weston's frame callback |
| offscreen target | no window | a window would open a second visible toplevel; WebKit falls back to surfaceless/pbuffer |
| view `initialize` | `set_size(w, h)` | the page has to fill libmali's window |
| view `get_renderer_host_fd` | socketpair; one byte per rendered frame → `frame_displayed` | lets the launcher count frames (`webkit_web_view_add_frame_displayed_callback`) |

### What libmali does

Checked in the live libmali (md5 `5b8969cb…`, the copy the TV runs):

- `eglGetDisplay` (0x121b60) first reads `/mtd_apexe/board/etc/wayland_seamless.xml` (0x2db5a0).
  - If that file enables `wayland_seamless`, libmali sets `MALI_EGL_PLATFORM=wayland` and `XDG_RUNTIME_DIR=/tmp`.
  - It also sets `MALI_WAYLAND_WIDTH`, `MALI_WAYLAND_HEIGHT` and `MALI_WAYLAND_MAXIMUM` from the file's `width`, `height` and `maximun` tags, overwriting any value the caller set.
  - Then it picks the window system from `MALI_EGL_PLATFORM`: `fbdev`, `wayland`, `gbm` or `nDrm`.
- Given no native display, the Wayland window system calls `wl_display_connect(NULL)` itself (0x13237e).
  - It retries every 20 ms for up to 0.8 s.
  - So the web process needs the real `WAYLAND_DISPLAY`. The fdo path scrambles it; direct mode must not.
- `window_surface_new` (0x136020) reads the first 32-bit word of the native window.
  - `0xdeadbeef` or 1..10 means "a real `wl_egl_window`".
  - Anything else, or NULL, gets "no valid native wl_window, created by mali":
    1. a `wl_surface` and `wl_egl_window` of `MALI_WAYLAND_WIDTH`×`MALI_WAYLAND_HEIGHT` (default 1920×1080);
    2. an `xdg_toplevel` titled `<program>_seamless`;
    3. `set_maximized` if `MALI_WAYLAND_MAXIMUM=1`;
    4. a commit, then `set_app_id("order_<MALI_WAYLAND_ORDER>")` and a roundtrip.
- **libmali ignores the size WebKit passes in.** So the view size has to equal `MALI_WAYLAND_WIDTH`×`MALI_WAYLAND_HEIGHT`. The backend logs a warning when it doesn't.
- The fbdev window keeps height ≥ 1 and both dimensions ≤ 16384, so its first word can never be read as a `wl_egl_window`.
- **The 10 ms `MALI-EXP` sleep in `display_window_buffer` now hits the web process on every swap.** `libmali-nodelay.so` has to be in the web process through the inherited `LD_PRELOAD`.

## Build and test

```sh
make          # build/libWPEBackend-titan.so for the TV (Buildroot 2023.02 toolchain)
make check    # builds libwpe 1.14.0 for the host, then runs test/test-backend under ASan/UBSan
```

The tests drive the backend through the real libwpe API, in the order and on the contexts WebKit 2.42.5 uses. They check:

- the libmali window-word rule for a range of sizes, the fbdev layout, and that the window handle stays put across a resize;
- that `frame_complete` arrives once per frame, never from inside `frame_rendered`, and on the context that was current at `initialize`;
- that a pending `frame_complete` is cancelled when the target is destroyed;
- that frames reach the view as `frame_displayed`, and the UI side stops cleanly when the web process goes away;
- that a UI process that stops reading never blocks rendering, and its exit causes no SIGPIPE;
- that the view can be destroyed from inside a `frame_displayed` callback;
- that the offscreen target has no window, the host client fd doesn't leak, and unknown loader objects return NULL.

## Launcher

`tools/titan-shell/titan-shell-render.c` has the direct mode built in
(`TITAN_RENDER_DIRECT=1`). In direct mode the launcher:

- loads `TITAN_RENDER_BACKEND` (default `libWPEBackend-titan.so`) instead of fdo;
- opens no Wayland connection, does no EGL and no `present.c` window, and leaves `WAYLAND_DISPLAY` alone;
- sizes the view to `TITAN_RENDER_WINDOW` (default 1920×1080, `TITAN_RENDER_SIZE` overrides);
- exports `MALI_WAYLAND_WIDTH`/`HEIGHT` equal to the view size, `MALI_WAYLAND_ORDER` = `TITAN_RENDER_ORDER` (default 7), and `MALI_EGL_PLATFORM=wayland`;
- counts frames with `webkit_web_view_add_frame_displayed_callback`;
- turns process swap on navigation off unless `TITAN_RENDER_PSON=1` (see "Found on the TV").

## Running on the TV

The page is **visible** (order 7, above the stock UI). Run this only when someone is at the TV.

1. Copy `build/libWPEBackend-titan.so` to `/mtd_rwarea/apdat/titan-shell/usr/lib/`, which is on `LD_LIBRARY_PATH` and is bind-mounted over `/usr/lib`.
2. Build `titan-render` from `tools/titan-shell/`.
3. Run:

   ```sh
   DIRECT=1 tools/titan-shell/tools/run_wpe_hw_panel.sh <log> <ms> <url>
   ```

   `TITAN_RENDER_ORDER=3` puts the page under the stock UI, for a hidden run.

What to look for in the log:

- **The window path:** `[mali-egl] ... platform: wayland` and `no valid native wl_window, created by mali` from the web process.
- **The sizes:** the `[wpe-titan] page …, libmali window …` line, with no "does not fill" warning.
- **The frame rate:** `[wpe-titan] N fps; paint+swap avg/max` per second. Compare it with off-screen (86 fps) and with the fdo path through `present.c` (about 28 fps under the launcher).
- **The 10 ms sleep:** if the `[MALI-EXP] delay 10ms` printf appears, the shim is not active in the web process.
- **Teardown:** the window should go away when `titan-render` exits.

## Found on the TV

- **Audio crash.** WebKit's `WebKitAudioSinkGStreamer` (`USE_WPEBACKEND_FDO_AUDIO_EXTENSION`) calls fdo's `wpe_audio_source_create()`, which casts the renderer backend's data to fdo's own type. With this backend the web process crashed when a media element started. WebKit patch `tools/wpe-build/patches/wpewebkit/0008-… (tpn256e-wpe-buildroot branch)` uses the extension only when fdo is the loaded backend. Nothing the backend returns could make the cast valid.
- **Stale window after a process swap.** WebKit keeps the previous page's web process, and libmali's window with it, at the same order. WebKit patch `0009-…` adds `WEBKIT_PROCESS_SWAP_ON_NAVIGATION=0`, which the harness sets in direct mode unless `TITAN_RENDER_PSON=1`.
  - Fixing it in the backend means owning the `wl_surface`: a real `wl_egl_window` plus our own `xdg_toplevel`. Then a stale page can be hidden, and the link that rendered last counts as the current page.
  - Owning the surface would also give the backend a seat for input.
- **Opaque region.** libmali sets none; it can't even create a `wl_region`. Its buffers are AB24 (ABGR8888) because WebKit insists on RGBA8888 with alpha 8. So the window is translucent where WebKit clears to 0, which is what the hole punch needs. Weston also redraws whatever is under a full-screen page.
  - Confirmed on the TV with `WAYLAND_DEBUG=client`: only `create_immed(…, 1920, 1080, 875708993 = AB24, 0)`, and no `set_opaque_region`.

## Not covered

- **Input:** none. Weston focuses libmali's window, which binds no seat, so a real launcher needs a key path of its own, as the stock browser has.
- **Several targets:** one web process with several pages would get one libmali window each, all at the same order.
- **Resize:** a page resize after start is not passed to libmali. Its window keeps the `MALI_WAYLAND_*` size.
