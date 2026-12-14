# 60 — NAM/NPC `generic` shortcut local URL launch

Date: 2026-12-14

Status: **REPORTED** (external hardware, `55PUS9050/12`, chassis `TPN258E`,
Novatek `NT72676`, firmware `058.010.032.001`); **VERIFIED** (static in the
extracted `ap0` of the lab firmware `TPA256E_V056.002.236.191`, and runtime on
the replacement lab board 2026-12-14).

## 1. Verdict

A local ARMHF process can register a temporary client with the TV's
`libnam.so` and invoke the AppManager `generic` shortcut to open an arbitrary
URL in the resident `nbrowser` process. The launch uses the existing browser
PID, requires no JointSpace app-list request, does not create a launcher tile,
and does not change firmware, boot files, or the SELinux policy. The shortcut
is declared in `nvt.app.ini` as `generic=y`, targeting `nbrowser` with the
`${PARAM}` URI substitution.

This is an app-layer control surface only. It is not root, not a persistence
mechanism, and not a private-app or tile registration mechanism.

## 2. Native chain

- `nvt.app.ini` declares `generic` as a shortcut to `nbrowser` with a
  `<uri>` parameter, a 1280×720 surface, and `xhr-origin-check:true`. The
  installed manifest also declares `browser`, `tvstore`, and `webui` shortcuts
  to the same target; `generic` uses the base Opera controller with spatial
  navigation enabled, while `browser` disables that preference.
- In `libnam.so`, a local client registers with `LIBNAM_APP_Register` and sends
  `LIBNAM_APP_SendCommand(0x106, &request)`. The request names `generic` and
  carries the URL in an 8 KiB argument field.
- `LIBNAM_APP_ProbeProcess("generic", response)` returns 16 bytes: word 0 is the
  browser PID and word 1 is the shortcut state. The observed launch transition
  is state `1` (background) to state `3` (active) with the same PID. State `3`
  can be closed with operation `1`; operation `2` requests the switch-on with
  the URL argument.

The ABI observed on the reporting unit:

| Item | Value |
| :--- | :--- |
| Library path | `/mtd_apexe/board/lib/nlib/libnam.so` |
| Exports | `LIBNAM_GetVersion`, `LIBNAM_APP_Register`, `LIBNAM_APP_Unregister`, `LIBNAM_APP_ProbeProcess`, `LIBNAM_APP_SendCommand` |
| Register callback shape | Three function pointers: get parameter, set parameter, send command |
| Request layout | `app[40]`, `argument[8192]`, `uint32_t operation` at `0x2028`, three reserved words; total `0x2038` |
| Command | `0x106` |
| Operations | `1` close, `2` switch on with URL |
| State words | PID, state (`0` stopped, `1` background, `2` foreground, `3` active/paused as observed on `generic`) |

## 3. Evidence

**REPORTED on `55PUS9050/12`, firmware `058.010.032.001`.** The Prometheus
project registered a unique client name from an ARMHF probe, read the existing
`nbrowser` PID, sent the `generic` switch-on with a diagnostic URL, and saw
`generic` change state from `1` to `3` while the browser PID stayed the same.
The local HTTP server received the page request. The test ran under SELinux
`Enforcing`, used the installed library and manifest in place, and left no
firmware or boot changes. The same work established that an already-open
`generic` window may need a close and return to state `1`/`2` before a new URL
is accepted. The source findings are from the Prometheus research tree
(GPL-3.0-or-later); this repo's probe is an independent MIT implementation of
the observed ABI.

**VERIFIED statically on the lab firmware `TPA256E_V056.002.236.191`.** The
extracted `ap0` contains `board/lib/nlib/libnam.so` with the same five exports
and a version string `v1.2.22 [20241029]` (the reporting unit used
`v1.2.21 [20241023]`). Its `board/data/nvt.app.ini` declares `generic=y` as a
shortcut to `nbrowser` with `${PARAM}`, `content-resolution":"1280x720"`, and
`xhr-origin-check:true`. **VERIFIED at runtime on the replacement lab board
(2026-12-14).** The probe reported `NAM version: v1.2.22 [20241029]` and
`generic pid=981 state=1`. Launching a local HTTP URL returned 0, kept the same
browser PID `981`, changed state to `3`, and the local server received `GET /`,
all under SELinux `Enforcing`. A second launch while state was `3` failed with
`generic shortcut is not ready (state 3)`; the close operation did not return
to state `1` or `2` within 3 s on this build. See
[baseline evidence](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2026-12-14-replacement-baseline.md).

## 4. Limits

- The external report comes from a `TPN258E`/`NT72676` unit. The lab runtime
  test ran on the replacement `TPN256E`/`NT72690` board with `056.002.236.191`;
  other models still need qualification.
- The shortcut opens a browser window, not a native app or input. It does not
  grant a private tile on the Titan OS home, does not change `nvt.app.ini`, and
  does not bypass DRM.
- The `generic` surface is 1280×720 in the manifest; the decoded video
  resolution and spatial-navigation behavior must be tested separately.
- Repeat launch while the shortcut stays in state `3` needs a working
  close/return path; the probe's close operation did not change state within
  3 s on the lab build.
- No claim is made about the `browser`, `tvstore`, or `webui` shortcut entries
  beyond their static manifest declarations.

## 5. Probe

[`tools/nam_shortcut.c`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/nam_shortcut.c) builds a small ARMHF probe:

```sh
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror \
  -o nam_shortcut tools/nam_shortcut.c -ldl
./nam_shortcut probe
printf '%s\n' 'http://192.0.2.10:8088/' | ./nam_shortcut launch
```

If `arm-linux-gnueabihf-gcc` is absent, Zig 0.17.1 builds the same armhf
binary: `zig cc -target arm-linux-gnueabihf -O2 -Wall -Wextra -Werror -o
nam_shortcut tools/nam_shortcut.c -ldl`. The 2026-12-14 runtime test used the
Zig-built binary.

`launch` reads one `http(s)` URL from stdin, registers a temporary NAM client,
closes an active `generic` shortcut when needed, sends the shortcut request, and
unregisters at exit. Host tests compile the probe against a fake `libnam.so`;
see `tests/test_nam_shortcut.py`. Use documentation addresses only and test on
owned hardware. The probe does not modify persistent files and does not relax
SELinux.

## References

- [App framework and startup surface](14-app-framework.md)
- [Webview, launcher, and native IPC](13-webview-launcher-ipc.md)
- [Titan OS control field reports](47-titanos-control-field-reports-2026-11-22.md)
- [DevView protocol and NetTV debug gate](51-devview-protocol-and-qa-loader-2026-12-12.md)
- [Native video HDR and rect-clip notes](61-novatek-native-video-hdr-rect-clip-2026-12-14.md)
