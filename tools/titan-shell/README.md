# titan-shell: WPE WebKit harness with hardware video for the TPN256E

A small launcher (`titan-render`) that runs WPE WebKit 2.42.5 on the TV next to
the stock software, plus the pieces that put hardware-decoded video on the
TV's video plane behind the page.

Status (2026-12-21): VERIFIED on a 50PUS7810/12 (TPN256E, Novatek NT72690,
firmware V056.010.035.001). This is a research harness, not a product: it runs
beside the stock browser, which still hosts the TV's own menus. Its home screen
is a page of its own, `launcher/` (see "Launcher page").

It needs the WPE runtime from `tools/wpe-build` (branch `tpn256e-wpe-buildroot`,
WebKit patches 0006-0012) and, for Widevine, the OpenCDM shim from
`tools/opencdm-shim` (branch `tpn256e-opencdm-shim-m4`). The page backend for
direct rendering is in `tools/wpebackend-titan`.

## What was verified

| Item | Result |
|---|---|
| Page rendering, direct mode, 1920x1080 | 55-59 fps above the stock UI |
| Hardware video behind the page (hole punch) | on the panel: H.264 720p30, VP9 576p, HEVC 8-bit and 10-bit 4K60, AV1 10-bit 4K60; hidden under the stock UI: H.264 4K30 |
| H.264 above 1080p120-equivalent (4K60) | TESTED-NEGATIVE: the decoder driver refuses it (`not_support event: 3`); 4K30 plays |
| Media Source Extensions, separate audio and video | 30 fps, 0 dropped, audio in step by a flash-and-beep check |
| Widevine + MSE (Shaka "Angel One" VP9 576p) | plays; decoder in non-secure mode (`Secured = 0`) |
| AAC audio | software decode to ALSA (`hw:0,1` through the firmware's dmix) |
| Remote control | started by the app manager in a spare slot, the page gets arrows, OK, Back, digits and channel keys as DOM key events; the Home button opens it through a hook in the TV's UI page (see `tools/wpebackend-titan`) |
| Home screen | with the hook installed the shell's home page comes up at power-on, on Home and after leaving an app started from it (about 2 s of the stock home first); double Home gives the stock home |
| The TV's own UI page in the shell | `TITAN_RENDER_PHI_HOST=1` loads it with the host functions it expects (`phi-host/`): it starts with no script errors, its window-state requests reach the shell, and remote keys reach it with the stock key codes (Back as 8, arrows 37-40, OK 13, colours 403-406, digits); without a back-end connection it opens no page and draws nothing. `MODE=phi` in the slot's `demo1.conf` runs it from the app manager |
| Remote buttons | arrows, OK, Back, digits (123 mode), channel up/down and TV / EXIT reach the shell; Source, Search, quick Settings, TV Guide, Info, Options, Subtitle, play/pause, volume and the app buttons stay with the firmware and the TV's UI. TV / EXIT is the firmware's "exit the app and watch TV" key |
| Starting the TV's apps | the home page asks the app manager to switch an app on (`test-pages/home-test.html`, Netflix tile); the app comes to the front and the shell is closed |
| Video size and aspect ratio | a 3840x2160 file reports 3840x2160 and a 640x480 file 640x480 (WebKit patch 0012); 4:3 video is pillarboxed inside the page's rectangle |
| 4K60 at 60 Mbit/s over Wi-Fi | bursts of dropped frames while the stock UI runs (CPU saturated); 0 drops at 20 Mbit/s |

### WPE WebKit 2.52.6 runtime (2026-12-22)

The launcher also runs WPE WebKit 2.52.6, installed next to the 2.42.5 runtime in
`/mtd_rwarea/apdat/titan-shell-252`. `TITAN_RENDER_RUNTIME` names the runtime tree
to use; the engine library in it (1.1 or 1.0 API) is picked automatically.
`tools/env-252.sh` is its environment, `tools/demo1-shell-252.sh` starts the home
page on it, and `tools/demo1-slot.sh` is what the app manager's slot runs: 2.52.6,
or 2.42.5 after three starts in a row that ended without a working page.

Checked hidden and muted: file playback, MSE, looping, HEVC 4K60 and H.264 4K30
with 0 dropped frames, Widevine (VP9 576p), recovery from a network stall. In
its real slot, with the remote: the home page after a cold boot, HEVC 4K60, starting
Netflix and coming back to the home page after it, Home and Back.

Back goes to the previous page unless the page handles the key itself; on the home
page it does nothing (`test-pages/back-test.html` checks this).

OPEN: the TV's own UI page with its back end and the
remote, secure (L1) decode path, HDR signalling, Dolby audio, an error instead
of a hang for an unsupported stream.

### Launcher page (2026-12-22)

`launcher/` is a plain page without animation, stored on the TV and opened as a
`file://` address (`URL=` in the slot's `demo1.conf`). It has a row of the user's
apps, a list of the Titan OS catalogue to add apps from (channel up/down jumps
between letters), and a page of TV settings. "Adding" an app only puts it in the
row (localStorage). Web apps open in this engine; Netflix, YouTube, Prime Video
and Disney+ are switched on through the app manager. `launcher/apps.js` is
generated: `launcher/make-apps.py titan-catalog.json > launcher/apps.js`.

The page talks to `titan-render` through
`window.webkit.messageHandlers.titan.postMessage`, which listens only while the
home page itself is loaded: `apps?`, `launch:<app>`, `open:720p:<url>`,
`open:1080p:<url>`, `ready`, `set:<name>:<value>` (`set:get:0` reads all). 720p
apps are zoomed by 1.5. If a page's web process dies the shell goes back to the
home page; a second death within a minute ends the shell.

TV settings go through the TV's own UI page: `titan-render` (`settings.c`)
listens on 127.0.0.1:28471 and `titan-settings.js` in that page
(`tools/wpebackend-titan/phi-hook`) fetches one command at a time, calls the
page's own function for it and sends the values back. Both sides need the same
token, a file made on the TV; installing it is described in
`tools/wpebackend-titan/README.md`.

| Item | Result |
|---|---|
| Launcher on the TV, hidden | loads, moves (40 steps in 44 ms), adds an app, opens it; added apps survive a restart |
| Reading the settings on the TV | 133-176 ms for all values |
| Changing a setting on the TV | only sharpness, written back at its present value; the others are tested on a PC against stand-ins |
| 282 catalogue web apps, hidden and muted, 12 s each | loading only: most load; about 20 did not finish or drew almost nothing |
| Page process crashes in that run | 39 apps, none after two changes: the GStreamer `gio` plugin (sound effects) and `runtime/etc/fonts.conf` |
| NOT TESTED | playback, sign-in and the remote in those apps; the sleep timer; channel up/down with the real remote |

The 2.52.6 runtime also needs the GStreamer plugins `gio`, `interleave` and
`id3demux`. The engine supports Widevine but not PlayReady.

## Files

| File | Purpose |
|---|---|
| `titan-shell-render.c`, `present.c`, `present.h` | the launcher `titan-render`; `present.c` is the older path that shows WPEBackend-fdo frames in a window of its own |
| `launcher/` | the home page, its app catalogue and the generator for it |
| `settings.c`, `settings.h`, `settings-test.c` | the listener for TV settings, and a PC program to test it with |
| `namapps.c`, `namapps.h` | asks the TV's app manager for an app's state and to switch an app on, for the home page's app tiles |
| `phi-host/` | page-side code that gives the TV's own UI page the host functions it expects (key constants, platform message channel, helper functions, speech stub), its tests, and a probe page |
| `runtime/share/mime/globs2` | a minimal file-type table for the runtime (`XDG_DATA_DIRS`): without one WebKit cannot open local HTML files |
| `runtime/etc/fonts.conf` | font names for the 2.52.6 runtime (`$R2/etc/fonts.conf`), using the TV's own font files |
| `gst-titanvideosink.c` | GStreamer bin `titanvideosink`: vendor decoder + vendor video-plane sink behind WebKit's hole punch |
| `mali-nodelay.c` | `LD_PRELOAD` shim that skips an unconditional 10 ms sleep in the vendor libmali's buffer swap |
| `nvtcompat.c` | one stub symbol so the vendor GStreamer plugins load in GStreamer 1.22 |
| `soup2-stub.c` | stand-in `libsoup-2.4.so.1` so the vendor video sink loads next to libsoup 3 (WPE 2.52 runtime only) |
| `wl-shot.c` | screenshot of what the stock Weston composites (graphics layer only; not for protected content) |
| `tools/` | run scripts (they `ssh tv`), kernel-log capture, a range-capable test server, the vendor plugin environment, `demo1-shell.sh` (the script the TV's app manager starts for the shell's slot), `namprobe.c` (app states from the app manager), `cdp_eval.py`/`cdp_console.py` (read a DevTools target), `wshandshake.c` (one WebSocket opening handshake) |
| `test-pages/` | plain test pages: page animation, file playback, MSE audio+video, EME, JS benchmark, cross-site navigation, remote-control keys, and `home-test.html`, a placeholder home page with app and test tiles |

## Why the video path is built this way

Each of these cost a debugging round on the TV:

- **Decoder inside the sink.** The vendor decoder (`omx_nvt_video_dec`) must be
  linked straight to the vendor sink (`nvtvideosink`). With a queue between
  them the display driver rejects every frame (`frame index does not match`
  in the kernel log). playbin always puts a queue in front of a video sink, so
  `titanvideosink` contains the decoder and takes compressed video; playbin
  then stops autoplugging at the demuxer. playbin3 (MSE) needs WebKit patch
  0011 for the same effect.
- **Explicit unmute.** `nvtvideosink` starts with the video plane muted and
  only unmutes when `screen-mute` is set to FALSE. Without that the pipeline
  runs cleanly and the screen stays black.
- **Panel coordinates.** The sink's `rect-clip` is in panel pixels (3840x2160
  on this model), not the 1920x1080 UI size.
- **AV1 name.** The vendor decoder calls AV1 `video/av1`; the bin translates
  from GStreamer's `video/x-av1`.
- **Aspect ratio.** WebKit's hole-punch rectangle is the element's box, not
  the fitted video, and the vendor sink stretches to whatever it is given. The
  bin reads width, height and pixel aspect ratio from its input caps and
  centres the video inside the rectangle (`TITAN_VIDEO_FIT=fill` stretches).
- **No disk cache.** `WPE_SHELL_DISABLE_MEDIA_DISK_CACHE=1`, or WebKit downloads
  a whole progressive file into `/tmp` (RAM on this TV) and stays paused until
  it has finished.
- **Stock windows.** The stock launcher's window lies between the page and the
  video plane. For tests `tools/hide_stock_windows.sh` makes it transparent
  for a set time with the firmware's own `nvt-wlc -a` and restores it.
- **Clean environment.** The app manager passes the firmware's own GStreamer
  settings to what it starts; with them WebKit loads the firmware's GStreamer
  1.18 plugins and media fails (`element qtdemux not found`). `demo1-shell.sh`
  starts the shell with `env -i`.
- **File-type table.** The runtime has no MIME database, so WebKit refused
  local HTML (`Frame load interrupted`); `runtime/share/mime/globs2` with
  `XDG_DATA_DIRS` fixes it.
- **Page storage on flash.** `XDG_DATA_HOME` must point at an existing,
  persistent folder; localStorage then lives in `wpe/localstorage/` there.
- **Frozen plugin cache.** Run with `GST_REGISTRY_UPDATE=no` and rebuild the
  cache with `tools/rebuild_gst_registry.sh`: a cache rebuilt inside a WPE run
  once blacklisted the OpenGL plugin.

## Build

`BR` is the Buildroot directory of the WPE build; `SYS` its sysroot.

```sh
CC=$BR/output/host/bin/arm-buildroot-linux-gnueabihf-gcc
SYS=$BR/output/host/arm-buildroot-linux-gnueabihf/sysroot

IN=../wpebackend-titan/input
$CC -O2 -Wall -Wextra --sysroot=$SYS -I$IN -I$SYS/usr/include/wpe-1.0 -o titan-render \
    titan-shell-render.c settings.c present.c namapps.c $IN/namkeys.c $IN/titan-keymap.c \
    -ldl -lpthread -lwayland-client -lwayland-egl -lEGL -lGLESv2
$CC -O2 -Wall -Wextra -shared -fPIC -fno-builtin-printf -o libmali-nodelay.so mali-nodelay.c -ldl
$CC -O2 -Wall -Wextra -shared -fPIC -o libnvtcompat.so nvtcompat.c
$CC -O2 -Wall -Wextra -Wno-unused-parameter -shared -fPIC --sysroot=$SYS \
    -I$SYS/usr/include/gstreamer-1.0 -I$SYS/usr/include/glib-2.0 -I$SYS/usr/lib/glib-2.0/include \
    -o libgsttitanvideosink.so gst-titanvideosink.c -lgstreamer-1.0 -lgobject-2.0 -lglib-2.0
```

On the TV the scripts expect the runtime under `/mtd_rwarea/apdat/titan-shell`
(`$R`): the shim in `$R/mali_shim/`, and in `$R/nvt/`: `libnvtcompat.so`, a
`gstomx.conf` with only the video decoder section, `lib` pointing at the
firmware's `board/lib`, `plugins/` with links to the two vendor plugins and
`libgsttitanvideosink.so`, and `prefer/` with links to the runtime's own
FFmpeg libraries. `tools/nvt-env.txt` is the matching environment.

## Run

Serve `test-pages/` to the TV with a server that honours HTTP Range (WebKit
rejects a 200 answer to a range request):

```sh
python3 tools/static_range_server.py <PC_IP> 8099 test-pages
```

Hidden under the stock UI (order 1), page only:

```sh
EXTRA_ENV="TITAN_RENDER_DIRECT=1 WPE_TITAN_STATS=1 TITAN_RENDER_ORDER=1" \
  tools/run_wpe_smoke.sh run.log 15000 board "http://<PC_IP>:8099/panel-test.html"
```

On the panel with hardware video (VISIBLE AND AUDIBLE):

```sh
tools/hide_stock_windows.sh 4 24
DIRECT=1 tools/run_wpe_hw_panel.sh run.log 29000 "http://<PC_IP>:8099/mse-av.html?muted=0"
```

`mse-av.html` needs fragmented MP4 files next to it; for example a
flash-and-beep sync clip:

```sh
ffmpeg -f lavfi -i "testsrc2=size=1280x720:rate=30,eq=brightness=-0.35,drawbox=x=0:y=0:w=iw:h=ih:color=white:t=fill:enable='lt(mod(t,1),0.1)'" \
       -f lavfi -i "aevalsrc='0.25*sin(2*PI*1000*t)*lt(mod(t,1),0.1)':sample_rate=48000:channel_layout=stereo" \
       -t 20 -c:v libx264 -profile:v main -pix_fmt yuv420p -g 30 -c:a aac sync.mp4
ffmpeg -i sync.mp4 -an -c:v copy -movflags +frag_keyframe+empty_moov+default_base_moof mse-v.mp4
ffmpeg -i sync.mp4 -vn -c:a copy -movflags +empty_moov+default_base_moof -frag_duration 2000000 mse-a.mp4
```

## Environment

| Variable | Meaning |
|---|---|
| `TITAN_RENDER_DIRECT=1` | the web process draws to the stock Weston itself (`tools/wpebackend-titan`) |
| `TITAN_RENDER_ORDER` | window order; the stock UI sits at 5, default 7 is on top, 1 is hidden |
| `TITAN_RENDER_WINDOW`, `TITAN_RENDER_SIZE` | window and view size, `WxH` |
| `TITAN_RENDER_PSON=1` | keep WebKit's process swap on navigation (off by default in direct mode) |
| `TITAN_RENDER_AUTOPLAY=0` | WebKit's default autoplay policy (the harness allows autoplay with sound) |
| `TITAN_RENDER_PRESENT=1`, `TITAN_RENDER_ALPHA=1` | the older fdo path: show frames in a window of our own, keep page alpha |
| `TITAN_RENDER_TIMEOUT_MS` | quit after this long; `0` = no limit (the run then ends when the app manager sends background or kill) |
| `TITAN_RENDER_NAM_APP=<name>` | direct mode: register with the TV's app manager and take remote keys from it (the process must have been started by the app manager; `tools/demo1-shell.sh` is the run script for its slot). Home while the shell is in front reloads the page given on the command line |
| `TITAN_RENDER_PHI_HOST=1` | host the TV's own UI page: inject `TITAN_RENDER_PHI_SHIM` (default `/swdl/telnet/phi-host-shim.js`) at document start, handle its platform messages (`phiHost`), allow file-URL access, transparent background. `TITAN_RENDER_PHI_SHOW`/`_FOCUS` set the initial window state |
| `TITAN_RENDER_KEYLOG=1` | host mode: log every key the page receives, with the focused element (listen-only test aid) |
| `TITAN_RENDER_APPS=<name,...>` | the TV apps (`nvt.app.ini` names) the home page may query and switch on through `window.webkit.messageHandlers.titan` (`"apps?"`, `"launch:<name>"`); only pages from the home page's origin are listened to |
| `TITAN_RENDER_SETTINGS_TOKEN=<file>` | turn the TV settings channel on, with the token in this file |
| `TITAN_RENDER_OK_FILE=<file>` | delete this file (the slot's count of failed starts) once the home page has reported `ready` and stayed up |
| `TITAN_RENDER_MUTED=1` | keep pages silent (tests) |
| `WEBKIT_GST_HOLEPUNCH_SINK=titanvideosink` | hardware video behind the page |
| `TITAN_VIDEO_SINK_INNER`, `TITAN_VIDEO_DECODER` | inner sink and decoder of the bin (`fakevideosink` discards frames; `none` = no decoder) |
| `TITAN_VIDEO_VIEW_SIZE`, `TITAN_VIDEO_PANEL_SIZE` | page size and video-plane size for the rectangle scaling |
| `TITAN_VIDEO_FIT` | `contain` (default) keeps the aspect ratio inside the rectangle; `fill` stretches |
| `MALI_NODELAY=0` | turn the swap-sleep shim off (try this first if tearing appears) |
