# Make your own launcher

Status: **VERIFIED** on one TV, a `50PUS7810/12` (chassis `TPN256E`, Novatek
NT72690, firmware `V056.010.035.001`). **OPEN** for every other model. On the
2023 `TPN236E` sets the TV's own UI runs in a different browser setup
(`nbrowser`), so do not install the pieces below there without checking each
one first.

A launcher here is **a web page**: HTML and JavaScript files stored on the TV.
A program, `titan-render`, shows the page full screen in its own WPE WebKit
engine and does what a page cannot: it receives the remote's keys, starts the
TV's apps and passes on TV settings. To make a launcher you only write the page.

The stock browser and UI keep running behind it. Volume, Source, the settings
menu, Netflix and live TV stay the TV's own. Pressing Home twice opens the
stock home.

## The page

[`tools/titan-shell/example-home/index.html`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/titan-shell/example-home/index.html)
is a complete, small example. Open it in a desktop browser to work on the
layout. The view is 1920x1080.

Keys arrive as ordinary DOM key events:

| Remote | `event.key` |
|---|---|
| arrows, OK | `ArrowUp`..., `Enter` |
| Back | `keyCode` 166 (`GoBack` / `BrowserBack`) |
| channel up / down | `PageUp` / `PageDown` |
| digits | `0`-`9` |

The page sends messages with
`window.webkit.messageHandlers.titan.postMessage(text)`. Only the home page
is listened to, not sites opened from it.

| Message | What it does | Answer, if the page defines it |
|---|---|---|
| `ready` | says that the page works; send it once it has drawn | none |
| `apps?` | asks for the state of the apps in `APPS=` | `titanShell.onApps({netflix: 2, ...})` |
| `launch:<app>` | switches on one of the TV's apps in `APPS=` | `titanShell.onLaunch(app, result)`, 0 is success |
| `open:1080p:<url>`, `open:720p:<url>` | opens a web address in this engine; Home returns | none |
| `set:<name>:<value>` | changes a TV setting | `titanShell.onSent(id)`, then `titanShell.onSettings(id, status, values)` |
| `set:get:0` | reads all settings | the same |

An app that is not in `APPS=` is ignored without an answer. `onSent` gives 0 for a refused command and -1 while another one is still
running. `titanShell.onHome()` is called when Home is pressed while the page is
in front.

There are 58 settings: picture, sound, Ambilight, timers, HDMI, network wake-up
and accessibility. Their names and limits are in
[`settings.c`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/titan-shell/settings.c); which call each one makes is
in [`titan-settings.js`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/wpebackend-titan/phi-hook/titan-settings.js).
Values are whole numbers from 0: `gamma`, `delta_volume` and `mixed_volume` are
sent with 4, 12 and 32 added. `values` is `name=value;name=value...` as read back
from the TV. A setting the TV does not have is missing there, so show only what
you get.

**Send `ready`.** The start script counts starts that end without a working
page, and after three it goes back to the older 2.42.5 runtime.

## Installing

You need a persistent root shell ([persistent root](persistent-root.md)), a way
in that does not depend on the TV's UI, and copies of every file you change.
A mistake in `nvt.app.ini` can keep the TV's UI from starting.

`$R` is `/mtd_rwarea/apdat/titan-shell`, `$R2` is
`/mtd_rwarea/apdat/titan-shell-252`. The 2.52.6 runtime uses some pieces in `$R`.

1. **Build** the engine
   ([`tools/wpe-build/wpe-2.52`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/wpe-build/wpe-2.52/README.md)), the
   page backend ([`tools/wpebackend-titan`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/wpebackend-titan/README.md))
   and `titan-render` with its helper libraries
   ([`tools/titan-shell`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/titan-shell/README.md), "Build").
2. **Runtime.** Copy the build's `usr/lib` and `usr/libexec` to `$R2/usr`, with
   `libWPEBackend-titan.so` in `$R2/usr/lib`, `titan-render` in `$R2`,
   `runtime/etc/fonts.conf` as `$R2/etc/fonts.conf` and `tools/env-252.sh` as
   `$R2/env.sh`. `$R2/nvt/prefer` holds links to the runtime's own FFmpeg
   libraries, and `soup2-stub.c` built as `libsoup-2.4.so.1`.
3. **Shared pieces** in `$R`: `mali_shim/`, `nvt/` and `share/mime`, as listed
   under "Build" in the `titan-shell` README. `$R/mali_shim` holds
   `libmali-nodelay.so` and links named `libEGL.so`, `libEGL.so.1`,
   `libGLESv2.so` and `libGLESv2.so.2` to the firmware's own.
4. **Start scripts.** `tools/demo1-shell-252.sh` goes to `$R2`,
   `tools/demo1-slot.sh` and `tools/demo1-shell.sh` to `$R`.
5. **Your page.** Put it in a folder such as `$R2/launcher` and name it in
   `$R/var/demo1.conf`:

   ```
   URL=file:///mtd_rwarea/apdat/titan-shell-252/launcher/index.html
   TIMEOUT_MS=0
   ORDER=4
   APPS=netflix,youtube,primevideo,disneyplus
   ```

6. **App slot, Home key and settings.** Add the `demo1` slot to `nvt.app.ini`,
   with `demo1-slot.sh` as its program, then install `titan-home.js` and
   `titan-settings.js`: see "Remote control and the Home button" in the
   [`wpebackend-titan` README](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/wpebackend-titan/README.md).
7. **Restart the TV.**

Test a page behind the stock UI first, with `TITAN_RENDER_ORDER=1` and
`TITAN_RENDER_MUTED=1`; see "Run" in the `titan-shell` README.

## Going back

- Pressing Home twice opens the stock home until the next single Home.
- An empty file `/mtd_rwarea/apdat/titan-shell/home-hook.disabled` turns the
  Home hook off.
- `$R2/home.disabled` selects the 2.42.5 runtime.
- To remove it all, put back the saved `index.html` and `nvt.app.ini` and
  restart.

## Security

**Open only sites you trust.** The engine runs as root, without WebKit's
sandbox, so a page that breaks out of WebKit controls the TV. The recipe adds
the 113 changes made on WebKit's 2.52 branch after 2.52.6 and 34 fixes taken
from newer versions, but it does not have every known fix: see "Security fixes"
in the [recipe's README](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/wpe-build/wpe-2.52/README.md). 2.54 has
more of them, but turns off the JavaScript JIT on 32-bit ARM. **OPEN:** running
the engine as a user with fewer rights.

## Limits

- Widevine works, in the decoder's non-secure mode. PlayReady does not, so apps
  that need it cannot play protected video. The TV's own Netflix, YouTube,
  Prime Video and Disney+ apps are not affected: they are started, not replaced.
- A site opened with `open:` runs in this engine and may expect the stock one.
