# DevView protocol, the launcher qa-test-bundle loader, and the NetTV debug gate file

Status: **REPORTED** on `50PUS7810/12` (`TPN256E`, `V056.010.026.001`) in the
same session as [doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md). The
maintainer has not reproduced it. Everything here is read-only mapping plus one
confirmed capability on the writable `/mtd_rwarea/titanos/mqttv/` path; nothing
new is written to flash.

Target:

| Field | Value |
| :--- | :--- |
| Model | Philips `50PUS7810/12` |
| Chassis | `TPN256E` |
| Firmware | `TPN256E_V056.010.026.001` (build date `2026-07-01`) |
| Kernel | `6.1.124-gd063554eebf5-ab6 aarch64` |
| Scope | Owner-authorized; all native-side decompilation is from the extracted vendor `.pkg` for this firmware |

## Why this doc exists

[Doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md) gets Chrome DevTools
onto the launcher UI without the DevView PIN by injecting
`--remote-debugging-port=9222` into `./bin/browser.out` via a `WRAPPER` shim.
This companion doc records what we learned about **what DevView actually does**
under the hood (the Partner-Portal protocol), a second **unauthenticated JS
injection point in the launcher** found while exploring (an on-boot loader for
`/mtd_rwarea/titanos/mqttv/qa-test-bundle.js`), and the **file that gates
Philips's own NetTV debug mode** (`/mnt/browser/nettv/enable_debug_port`). The
PIN bypass itself remains server-side; this doc does not demonstrate one.

## DevView Partner-Portal protocol

Captured with a HAR export from Chrome DevTools attached to the `TPV TV` target
after it navigated the launcher to DevView:

| Step | Request | Response |
| :--- | :--- | :--- |
| 1. Request PIN | `POST https://partners.titanos.tv/tv/api/devices/link`<br>body: `{"macAddress":"<REDACTED>","deviceId":"<REDACTED>"}` | `200 {"pin":"XXXXXX"}` |
| 2. Display PIN | — (local UI) | DevView renders the 6-character code on screen |
| 3. Poll for link | `GET /tv/api/devices/check?deviceId=<id>&macAddress=<mac>&pin=<pin>` | `404 "Device still not linked"` while a developer has not yet validated the PIN; `200 <linking payload>` after validation |
| 4. Linked | — | DevView JS (`index-BbcTL48Y.js`) acts on the 200 payload |

Key technical observations:

- Both `/link` and `/check` are **unauthenticated**: the TV sends only its
  `deviceId` + `macAddress` (and the PIN for `/check`); no `Authorization`
  header on either request in our capture. Security relies on the gating being
  entirely at the developer-portal side — a developer must sign in to their
  Partner-Portal account and enter the PIN there, which is the step the TV
  cannot perform.
- The PIN is a **~60 s one-time 6-char random nonce** generated server-side.
- DevView itself is loaded in the TV's existing TPV Vewd/Opera launcher browser
  (`./bin/browser.out`). A `before`/`after` snapshot of opening DevView on the
  TV showed **no new processes, no new listening ports, no `browser.out`
  restart, no new environment variable** on the TV side. DevView adds local
  state only after the server validates a PIN.
- Separately, Chrome DevTools attached to DevView's own CDP target
  (`https://devview.titanos.tv/device-link`) saw the page's console log a
  pretty-printed JWT with a **device-scoped payload** (`iss: "production"`,
  `scope: ["device"]`, `exp - iat = 3600` s, HS256 signature). The JWT claims
  include the device UUID, consumer id, country code, model, firmware, IAB
  consent string, and advertising id. It is unused for the pairing POST
  itself in this capture; it is how the TV identifies itself elsewhere in the
  Titan OS stack (not analysed further here).

The HAR used for this capture holds a real TV's JWT and device id and is not
checked in.

## The launcher's unauthenticated JS loader

While reading `/mtd_apexe/board/mframework/webui/PHI/page/pages/base/shim.js`
(the `onload="start()"` script that `index.html` loads last), we found this
block at line 377:

```js
setTimeout(() => {
    const e = "file:///mtd_rwarea/titanos/mqttv/qa-test-bundle.js";
    const t = document.createElement("script");
    t.onload  = () => uiLog("loaded is finished: " + e);
    t.onerror = () => uiLog("Failed to load script");
    t.src = e;
    document.head.appendChild(t);
}, 8e3);
```

The launcher dynamically `<script>`-loads an arbitrary JS file from
`/mtd_rwarea/titanos/mqttv/qa-test-bundle.js` **8 seconds after the launcher
page init**, with no authentication, no origin check, and no integrity check.
The path is a developer QA hook the vendor left shipped on release firmware;
`/mtd_rwarea/titanos/mqttv/` is drwxrwxrwx (SELinux type aside, the file
permissions are world-writable) and the file is not present on a stock boot.

Capability: dropping a file at that path yields **arbitrary JS execution in the
TV launcher's full global context** on the next page init. Verified on hardware
by writing a benign payload that logged `[QA-TEST-BUNDLE] loaded at <ts>`,
enumerated **1,406 `window.Rpc*` globals** (the full native-bridge RPC API
surface at runtime), and exposed `window.__QA_RPC_LIST__` /
`window.__QA_CALL__(name, params)` helpers for subsequent DevTools Console
exploration. The `shim.js:379 loaded is finished: file:///mtd_rwarea/titanos/mqttv/qa-test-bundle.js`
line appeared in the live Console, confirming the shim's own onload callback.

This is useful in combination with [doc 50's](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md)
WRAPPER CDP shim: run Chrome DevTools against the TPV TV target, drop
`qa-test-bundle.js`, trigger a launcher-page init, then interactively call any
of the 1,406 native-bridge methods from the Console. It is also a potential
**cold-boot persistence vector** — anything dropped at that path survives
reboots because it's on the `apdat` partition. Treat it with the same care as
`persist_root.sh`: it's a durable change to a writable partition that runs with
the launcher's privileges.

## The NetTV debug gate file

The native backing for `RpcSystemFactoryNetTVDebugSet(netTVDebugFlag)` is in
`/mtd_apexe/board/mframework/tvfw/rpc_plugins/01/libsetupplugin.so`:

| Symbol | Role |
| :--- | :--- |
| `CSetupPlugin::SetNetTVDebugEnale(Json::Value*)` | Validates the JSON param, extracts `netTVDebugFlag` via `safeReadInt`, delegates to `CFactoryImpl` |
| `CFactoryImpl::SetNetTVDebugEnale(int)` | Fetches the `SocMwFactoryMgr` instance and forwards the flag |
| `SocMwFactoryMgr::FactorySetNetTVDebugFlag(unsigned char)` | **The actual implementation** — in `libsocmw.so` |

Decompiled from `libsocmw.so` (`FactorySetNetTVDebugFlag` at VA `0x3e48ad`,
`0x1e4` bytes, Thumb, confirmed against assembly):

```c
int FactorySetNetTVDebugFlag(unsigned char flag) {
    log("Enter");
    if (flag != 0 && flag != 1) {
        log("FactorySetNetTVDebugFlag error param!");
        return -1;
    }
    if (flag == 0) {
        // disable: delete the gate file
        if (unlink_wrapper(port_file, suffix) != 0) {
            log("error (unlink failed)");
            return -1;
        }
        close_or_free(fd);
    } else {
        // enable: ensure the gate file exists
        if (some_setup(this) != 0) {
            // compose path, open-for-write the gate file, destroy locals
            ...
        }
    }
    return 0;  // success
}
```

The constant that holds the file path, `socMWFacNetTVDebugEnablePortFile` (VA
`0x63bfc8` in `libsocmw.so`), is a `const char*` pointing at:

**`/mnt/browser/nettv/enable_debug_port`**

`/mnt/browser` is a symlink to `/mtd_rwarea/browser/`; the real path is
`/mtd_rwarea/browser/nettv/enable_debug_port`. The file is absent on a stock
boot; **its presence is what flips NetTV into debug mode.** On hardware the
directory shows:

```
drwxrwxrwx. 3 idtv idtv system_u:object_r:tpvopera_t 4096 … /mnt/browser/nettv
-rwxrwxrwx. 1 idtv idtv … JWTRefreshTime.txt
drwxrwxrwx. 2 idtv idtv … debug_setting
-rwxrwxrwx. 1 idtv idtv … nettv_ver.txt
-rwxrwxrwx. 1 idtv idtv … potamoi_ver.txt
-rw-rw-rw-. 1 idtv idtv … sp_signon_done
(no enable_debug_port)
```

### What we could NOT do (yet)

From a `persist_root.sh` shell (`id -Z` = `system_u:system_r:initrc_t`) on this
firmware:

- `touch /mnt/browser/nettv/enable_debug_port` returns **Permission denied**.
  The directory's SELinux type is `tpvopera_t`; `initrc_t` has no write
  permission on it under the stock policy.
- `runcon -t unconfined_t touch …` also fails on this firmware under the stock
  policy (same denial; `unconfined_t` has no `file_create` on `tpvopera_t`
  objects either).
- The RPC path `setup.factory.NetTV.Debug.set {netTVDebugFlag:1}` reaches the
  native handler (verified by win-manager console logging `SR:` lines with the
  exact params), but returns `SR:1` (error). Reading the decompiled handler
  above, the propagation chain is:
  `CFactoryImpl::SetNetTVDebugEnale` returns 1 on success and 0 on failure to
  `CSetupPlugin::SetNetTVDebugEnale`, which returns the same to the RPC
  dispatcher; the dispatcher wraps the native "success" into `result:0` and
  "failure" into `result:1`. The SR:1 we observe means the native
  `FactorySetNetTVDebugFlag(1)` returned non-zero, consistent with the file
  write failing — `framework-daemon`'s own domain also cannot create
  `tpvopera_t` files under the stock policy.

So the gate is **real and correctly located**, but the stock SELinux policy
(`policyvers 33`, `294139` bytes, loaded, `Enforcing`) blocks all our
tested write paths. The public repo's documented v33 all-types-permissive
policy ([doc 15](15-selinux-runtime-control.md)) would lift this and is the
next step we'd take on this unit; nothing in this PR loads that policy.

## RPC catalog snapshot (useful reference for future work)

From the live `window.Rpc*` enumeration, grouped by prefix (top of 1,406):

| Prefix | Count |
| :--- | --: |
| `RpcSetup*` | 108 |
| `RpcSystem*` | 93 |
| `RpcFactory*` | 87 |
| `RpcPicture*` | 85 |
| `RpcDvbs*` | 54 |
| `RpcSound*` | 53 |
| `RpcPlay*` | 46 |
| `RpcTeletext*` | 45 |
| `RpcNetwork*` | 44 |
| `RpcChannel*` | 43 |
| `RpcStoragemedia*` | 33 |
| `RpcDemome*` | 25 |
| `RpcSam*` | 25 |

Headline debug/developer-looking methods (filtered `/debug\|dev\|qa/i`):

- `RpcSystemDebugMenuGet` / `RpcSystemDebugMenuSet` — hidden debug menu toggle
  (both return `SR:1` from `initrc_t` on this firmware without the permissive
  policy loaded)
- `RpcSystemFactoryNetTVDebugGet` / `RpcSystemFactoryNetTVDebugSet` — the file
  gate above; Get works and reports `{netTVDebugFlag: 0}`, Set returns `SR:1`
  as noted
- `RpcDemomeSetAiPQAutostart` — DemoMe (shop-mode) auto-start of the AI-PQ
  demo content
- `RpcSystemFactoryNetTVDebugGet`-style reads that work under the stock policy:
  `RpcFactoryModeEnableGet` → `{FactoryModeEnable:0}`, `GetFactoryMode` →
  `{FactoryMode:0}`, `RpcFactoryUartRxModeGet` → `{FactoryUartMode:0}`,
  `RpcFactoryvirginModeGet` → `{mode:0}`.

The last three Get results are **new data for the repo**: on this unit the
TV ships with **UART RX disabled** in software and **Factory / Virgin mode
off**. The `RpcFactoryEnableUartRx` setter exists (symmetrical with the Get)
and in principle could flip the ioctl that would make the hardware serial RX
responsive — the public doc 12 lists UART RX as **DEAD**. On the stock policy
the setter returns `SR:1` from `initrc_t`, but the finding that **the setter
exists at all** reframes the UART-RX dead-end: it may be a policy barrier,
not a hardware/boot one. Not independently verified further.

## Reading the WRAPPER signature for direct Rpc calls

`window.Rpc*` helpers are generated with this minified wrapper shape:

```js
function (e) {
    e === undefined && (e = {});
    return l("<rpc.method.name>", p({}, e.params), e.completeCallback);
}
```

I.e. **a single object argument of shape `{ params: {...}, completeCallback: fn }`**.
Passing `{netTVDebugFlag: 1}` directly makes `e.params` undefined — the
request reaches the backend with `"params":{}` and the plugin logs
`safeReadInt error!`. The correct shape is
`Rpc<Name>({ params: { netTVDebugFlag: 1 } })`. Documenting this because the
rest of the catalog shares the wrapper; anyone exploring from the Console or a
qa-test-bundle needs this detail.

## File transfer method

Everything here was pulled off the TV with the same `busybox httpd + wget`
pattern described in
[doc 50's companion guide](../guides/chrome-devtools-without-devview.md).
Partial sample:

```sh
# on TV
/usr/sbin/iptables -w 5 -I INPUT 1 -p tcp --dport 8081 -j ACCEPT
/tmp/persist/busybox httpd -p 8081 -h / &

# on PC
wget -O shim.js      http://<TV_IP>:8081/mtd_apexe/board/mframework/webui/PHI/page/pages/base/shim.js
wget -O win-manager.js http://<TV_IP>:8081/mtd_apexe/board/mframework/webui/PHI/page/lib/win-manager.js
wget -O index.html   http://<TV_IP>:8081/mtd_apexe/board/mframework/webui/PHI/page/index.html
```

The WebSocket upgrade to `ws://127.0.0.1:28001/jsonrpc` is the launcher's
RPC bridge; HAR captures the upgrade response (status 101) but not WebSocket
frames. For the RPC frame-level view, run Chrome DevTools against the
TPV TV target, open the Network tab, click the ws upgrade row, and switch to
the **Messages** sub-panel — it shows every request/response frame live.

## Open questions

- Whether the v33 all-types-permissive SELinux policy from doc 15, loaded on
  this unit's exact kernel, unblocks the stock-policy-denied writes
  (`enable_debug_port`, `RpcSystemFactoryNetTVDebugSet`,
  `RpcFactoryEnableUartRx`). Not attempted in this PR.
- Whether `RpcFactoryEnableUartRx(1)` actually flips the serial-RX hardware
  path on this platform, or whether the ioctl succeeds but the UART driver
  still ignores received bytes (the "DEAD" status in doc 12 was observed from
  the hardware side, not from this software flag).
- What DevView's `index-BbcTL48Y.js` does with a 200 link response, exactly.
  The bundle is 688 KB and heavily minified; a monkey-patch of `fetch()` in
  the DevView target's DevTools Console would force the success path with a
  mocked JSON body and reveal the next action without needing a Partner-Portal
  account. Not attempted.

## Files referenced

Native (from `extracted_010026/`):
- `10_ap_root/board/mframework/webui/PHI/page/index.html`
- `10_ap_root/board/mframework/webui/PHI/page/lib/win-manager.js`
- `10_ap_root/board/mframework/webui/PHI/page/pages/base/shim.js`
- `10_ap_root/board/mframework/tvfw/rpc_plugins/01/libsetupplugin.so` — `CSetupPlugin::{Set,Get}NetTVDebugEnale`, `CFactoryImpl::{Set,Get}NetTVDebugEnale`
- `10_ap_root/board/lib/libsocmw.so` — `SocMwFactoryMgr::{Factory{Set,Get}NetTVDebugFlag}`, `socMWFacNetTVDebugEnablePortFile` static (the file path)

Runtime (on the TV, writable):
- `/mtd_rwarea/titanos/mqttv/qa-test-bundle.js` — the launcher's dynamic JS loader target
- `/mnt/browser/nettv/enable_debug_port` → `/mtd_rwarea/browser/nettv/enable_debug_port` — the NetTV debug gate file
