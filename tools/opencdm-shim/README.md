# opencdm-shim — OpenCDM bridge over the stock Widevine CE CDM

A small `libocdm.so.0` that makes WPE WebKit's ENABLE_THUNDER=ON EME path
usable with the TV's existing Widevine CE CDM 16.3/16.4 (Philips TPN256E,
Novatek NT72690). No Thunder framework, no OpenCDM upstream library.

The library name is `ocdm` (not `thunder`) because that's what WPE's
`Source/cmake/FindThunder.cmake` searches for (`find_library(... NAMES ocdm)`);
`thunder` is only the pkg-config module name (`pkg_check_modules(PC_THUNDER
QUIET thunder)`), matching upstream Thunder/OpenCDM naming.

The shim:

- Exports the 15 `opencdm_*` C symbols WPE WebKit 2.42.5 links against: 14
  from `open_cdm.h` and `opencdm_gstreamer_session_decrypt`.
- Loads `libwvsrvapi.so` + `libwidevine_ce_cdm_shared.so` lazily and maps
  each OpenCDM session onto one `widevine::Cdm` session.
- Gets the device certificate itself the first time a session needs one
  (see [Provisioning](#provisioning)).
- Routes the CDM's messages and key-status changes back to WPE through the
  per-session OpenCDM callbacks, and runs the host timer the CDM needs for
  licence renewal and expiry.
- Decrypts samples into ordinary memory for a software decoder.
- Does NOT bypass, modify, or weaken the Widevine protection. It drives the
  TV's own CDM through that CDM's public API — the path the stock browser
  uses — and every key stays inside the CDM and its trusted application.

## Status

Verified on the author's unit on 2026-12-21 through WPE WebKit 2.42.5 and
`eme-smoke.html`, with both CDM builds the firmware carries (16.4.0 in
`/mtd_apexe/board/lib`, the default, and 16.3.0 in the NVT browser package):

| Step | Result |
| --- | --- |
| `requestMediaKeySystemAccess` → `createMediaKeys` → `setMediaKeys` | works |
| Provisioning inside the shim (one HTTPS POST) | works; certificate stored in `THUNDER_WV_STORAGE` |
| `generateRequest` → `license-request` message | works (about 2.2 KB) |
| Licence from Shaka's Widevine test proxy → `update()` | works; 5 keys `usable` |
| `Cdm::decrypt` of encrypted VP9/WebM, decoded by `vp9dec` | works; frames reach the WPE compositor |
| CDM policy timer | armed and delivered |
| Licence and media fetched by the page over HTTPS | works once the runtime has the TLS module (see below) |

Not exercised yet: audio, `cbcs` content, licence renewal, persistent
sessions (`load` answers "no such session", `remove` handles temporary
sessions only), a real service's licence policy.

| OpenCDM function | State |
| --- | --- |
| `opencdm_is_type_supported` | `com.widevine.alpha` only |
| `opencdm_create_system` / `_destruct_system` | done |
| `opencdm_system_supports_server_certificate` / `_set_server_certificate` | done; installed for the licensing role |
| `opencdm_construct_session` | `createSession` + `generateRequest`, provisioning first if needed |
| `opencdm_session_update` | `Cdm::update`, then key statuses to WPE |
| `opencdm_session_status` / `opencdm_get_system_session` | from the statuses the CDM last reported; lookup stays within one `OpenCDMSystem` |
| `opencdm_gstreamer_session_decrypt` | `Cdm::decrypt` to ordinary memory |
| `opencdm_session_close` | done |
| `opencdm_session_load` / `_remove` | temporary sessions only |

## Files

- `open_cdm.h` — API declarations (global-scope C) per WPE 2.42.5 expectations
- `open_cdm_adapter.h` — `opencdm_gstreamer_session_decrypt` entry point
- `libThunder.cpp` — the OpenCDM API: session registry, provisioning,
  event routing to WPE, GStreamer buffer handling for decrypt
- `widevine_cdm.{h,cpp}` — C wrapper around the CDM: dlopen, hand-rolled
  Itanium-ABI vtables for `IStorage`, `IClock`, `ITimer`, `IEventListener`,
  calls into the CDM by vtable slot, the timer thread
- `https_post.{h,cpp}` — one blocking HTTPS POST through the TV's own libcurl
- `test_shim.cpp` — standalone driver for the OpenCDM surface
- `eme-smoke.html` — browser-side EME test page
- `libThunder.ver` — linker version script, exports only the OpenCDM surface
- `thunder.pc.in` — pkg-config template for `FindThunder.cmake` in WPE's build
- `build.sh` — Buildroot cross-compile

## Build

```sh
# First build the WPE 2.42.5 toolchain with tools/wpe-build/build-wpe.sh.
BR=/path/to/buildroot-2023.02 ./build.sh
```

Requires the Buildroot 2023.02.11 toolchain under `$BR/output/host/`.
Produces `libocdm.so.0.1.0` (SONAME `libocdm.so.0`, about 80 KB, max
GLIBC_2.34 / GLIBCXX_3.4.30) and the `test_shim` driver.

## Run (standalone, TV)

```sh
LD_LIBRARY_PATH=<shim-dir>:/mtd_apexe/board/com.nvt.opera/lib:/mtd_apexe/board/lib:<wpe-pkg>/usr/lib \
THUNDER_SHIM_LOG=1 \
THUNDER_WV_STORAGE=/mtd_rwarea/thunder-widevine-store \
THUNDER_WVSRV_PATH=/mtd_apexe/board/com.nvt.opera/lib/libwvsrvapi.so \
THUNDER_CDM_PATH=/mtd_apexe/board/com.nvt.opera/lib/libwidevine_ce_cdm_shared.so \
./test_shim
```

On a storage directory without a device certificate this provisions the
device (one HTTPS POST to the provisioning service) unless
`THUNDER_WV_PROVISION=app` is set. Expected shape of the output, vendor
library chatter removed:

```
[Thunder] Cdm::createSession rc=101
[wv] Cdm::isProvisioned = 0
[wv] Cdm::getProvisioningRequest = 0 len=<about 1.1 KB>
[wv-stg] write("cert.bin", ...) -> OK
[wv] Cdm::handleProvisioningResponse = 0
[Thunder] Cdm::createSession after provisioning rc=0
[Thunder] CDM message type=0 len=<about 2.2 KB>
  [cb] process_challenge type=0 payload=<same> bytes
[4] construct_session rc=0x0
```

Later runs go straight to `Cdm::createSession rc=0`.

## Run (WPE WebKit)

WPE needs three things from its embedder and build before a page gets as
far as the shim:

1. `WebKitSettings` `enable-encrypted-media` and `enable-mediasource` set.
2. A `permission-request` handler that allows
   `WebKitMediaKeySystemPermissionRequest`. WebKit's default handler denies
   it and `requestMediaKeySystemAccess` then rejects with
   `NotSupportedError`. The shim log is misleading in that case: WebKit
   still probes and creates the CDM while tearing the denied request down.
3. A TLS backend. WPE's libsoup takes TLS from a GIO module, so the
   Buildroot build needs `BR2_PACKAGE_LIBSOUP_SSL=y` (glib-networking with
   GnuTLS); without it no `https://` URL loads, licence servers included.
   Two things matter when that module is installed next to the firmware's
   libraries. The firmware has its own `libgnutls.so.30` earlier on the
   harness's library path, so the module needs an RPATH to the runtime's
   copy. And GnuTLS's default trust store has to name a CA bundle the TV
   has; the firmware's read-only one is `/mtd_apexe/board/bin/cacert.pem`.

`eme-smoke.html` drives the flow step by step; its header documents the
query parameters.

## Environment

| Variable | Meaning | Default |
| --- | --- | --- |
| `THUNDER_WVSRV_PATH` | `libwvsrvapi.so` | `/mtd_apexe/board/lib/libwvsrvapi.so` |
| `THUNDER_CDM_PATH` | `libwidevine_ce_cdm_shared.so` | same directory |
| `THUNDER_WV_UUID` | 32 hex digit trusted-application UUID | `983e58f1f5ffac4789a1d73fb968f740` (nvtsvppr40) |
| `THUNDER_WV_STORAGE` | directory for the CDM's files (usage table, device certificate) | `/mtd_rwarea/thunder-widevine-store` |
| `THUNDER_WV_PROVISION` | `app` hands provisioning to the page | provision inside the shim |
| `THUNDER_WV_PROVISION_URL` | provisioning endpoint | the one built into the loaded CDM |
| `THUNDER_CURL_PATH` | libcurl used for provisioning | `/mtd_apexe/board/lib/libcurl.so.4` |
| `THUNDER_CURL_PRELOAD` | colon-separated libraries loaded before libcurl | the firmware's c-ares and OpenSSL 3 |
| `THUNDER_CA_BUNDLE` | CA bundle for that request | `/mtd_apexe/board/bin/cacert.pem` (read-only firmware copy) |
| `THUNDER_SHIM_LOG` | set to anything but `0` for `[Thunder]`/`[wv]` logging to stderr | off |
| `THUNDER_SHIM_LOG_FILE` | append the `[Thunder]` lines to this file instead | stderr |
| `THUNDER_WV_LOGLEVEL` | the CDM's own log level, -1 (silent) to 4 (verbose) | 0 (errors) |

The logs carry sizes, statuses and file names. Message payloads are never
logged; they identify the device.

## Provisioning

A CDM storage directory starts without a device certificate, and the first
`createSession` returns `101` (needs device certificate). The CDM leaves
fetching one to its host. The shim then:

1. Asks the CDM for a provisioning request.
2. POSTs it to the provisioning endpoint. The request is base64url text and
   travels in the `signedRequest` query parameter with an empty body. The
   endpoint is read from the loaded CDM's own read-only data, so the shim
   carries no copy of it.
3. Hands the JSON response to the CDM, which stores the certificate in
   `THUNDER_WV_STORAGE`, and retries `createSession`.

The POST goes through the firmware's own libcurl with certificate and host
verification on. It blocks the calling thread (WebKit's main thread in the
WebProcess) for the one request, for 15 seconds at most. Failed attempts
back off from 30 seconds up to 16 minutes so a retrying page cannot hammer
the service. Running `test_shim` once after installing provisions the
storage directory outside the browser, so no page ever waits for it.

With `THUNDER_WV_PROVISION=app` the request goes to the page instead, as an
EME `individualization-request` message, and the page's `update()` carries
the response back. Most players send every message to the licence server,
which is why this is not the default.

## Threading and events

- The CDM is not thread-safe. Every call into it holds one lock
  (`CdmCall` in `widevine_cdm.cpp`); decrypt calls from GStreamer streaming
  threads, the timer thread and WebKit's main thread all serialise on it.
- The CDM raises events synchronously inside those calls. The wrapper
  queues them and hands them to the shim after the call has returned and
  the lock is released, so the handler can call the CDM again (it reads the
  key statuses that way).
- WPE's callbacks only queue work onto WebKit's main thread, so the shim
  raises them from whichever thread the event surfaced on, while holding
  the session-registry lock. Closing or destroying a session takes the same
  lock, which is what guarantees no callback is in flight afterwards.
- WPE completes a page's `update()` only when a `keys_updated` or challenge
  notification follows it. If the CDM raised neither, the shim announces
  the key statuses as they stand.
- Key statuses are read under the CDM lock and announced under the registry
  lock, so two threads can finish in the opposite order. Each read carries
  a generation number and an announcement older than the last one is
  dropped.
- Messages to WPE carry a `"<digit>:Type:"` prefix that WPE reads as the
  EME message type (0 request, 1 renewal, 2 release, 3 individualization).

## ABI notes, so nobody rediscovers them

1. **Interface vtable layout**: the CDM's host interfaces declare their
   destructor last, so under the Itanium C++ ABI the D1/D0 pair sits at the
   END of each vtable, after the methods. A `{to, ti, D1, D0, methods…}`
   layout shifts every call by two slots; because a no-op destructor leaves
   a nonzero in r0 which reads as `true`, the symptoms look like "it works"
   until the first out-param method.

2. **Interface pointer lifetime**: `Cdm::initialize` keeps the `IStorage`,
   `IClock`, `ITimer` pointers process-wide and `Cdm::create` keeps the
   listener and storage pointers. They must outlive the CDM; stack locals
   crash later, deep inside `CdmEngine::OpenSession`.

3. **`Cdm` vtable slots (16.3)**, read from the `CdmImpl` vtable in the
   live binary, whose symbol table names every entry: `onTimerExpired`=0,
   destructors=1..2, `setServiceCertificate`=3, `isProvisioned`=9,
   `getProvisioningRequest`=10, `handleProvisioningResponse`=11,
   `createSession`=18, `generateRequest`=19, `load`=20, `update`=21,
   `getKeyStatuses`=24, `close`=27, `remove`=28, `decrypt(batch)`=30,
   `decrypt(session, batch)`=31. The 16.4.0 binary's table has the same
   signatures in the same slots.

4. **Enum numbering differs from OpenCDM's**: the CDM's session types are
   0 temporary, 1 persistent licence, 2 persistent usage record (OpenCDM
   swaps the last two). Its key statuses are 0 usable, 1 expired, 2 output
   restricted, 3 pending, 4 internal error, 5 released.

5. **`std::string` and `std::map`**: Buildroot GCC 12.3 and the TV's
   `libstdc++.so.6.0.30` share the ABI the CDM was built against. The
   hand-rolled `stdstr_t` mirrors the 32-bit SSO layout
   `{char* data; size_t length; union { char local[16]; size_t capacity; }}`
   (capacity excludes the NUL). Key statuses come back in a real
   `std::map<std::string, int>`, layout-compatible with the CDM's map of an
   int-sized enum.

6. **Decrypt structs** are plain 32-bit C layouts: a 36-byte sample
   (input buffer + output buffer) and a 36-byte batch. `is_secure = false`
   selects ordinary output memory even though the CDM is initialised for
   opaque secure handles.

## Storage

The CDM keeps its device certificate and usage table in
`THUNDER_WV_STORAGE` through the shim's storage callbacks. Writes go to a
temporary file that is synced and renamed over the old one, so a power cut
leaves the previous file intact. File names come from the CDM; one that
could leave the directory is refused.

## Limits and open work

- **WPE's own Thunder glue** has two robustness defects the shim cannot work
  around: a null failure message in `MediaKeySession.load()` and a session
  left open when its owner is destroyed. The WPE 2.42.5 recipe patches both
  (`tools/wpe-build/patches/wpewebkit/0004-*` and `0005-*`); the 2.52.6
  recipe carries the session-lifetime fix. Use a patched runtime before
  relying on persistent sessions.

- **Privacy mode is off.** The CDM is created without it, so the client
  identification in licence requests is not encrypted to the licence
  service. Turning it on needs the service-certificate request round trip
  that the CDM leaves to its host.
- **Software decode only, video only so far.** Decrypting to ordinary memory
  works where the licence allows it (it did for the test content). Audio
  tracks have not been through it. Content whose licence
  demands the secure video path needs the TV's hardware decoder and secure
  buffers, which this does not touch.
- **Persistent sessions** are not stored or reloaded.
- **Output aliasing**: each sample is decrypted into a scratch buffer and
  copied back, because whether this OEMCrypto accepts in-place output is
  not established.
- **Client information** sent to licence servers is a fixed description of
  this host (`opencdm-shim` on a TPN256E); a production integration may
  need the values a service expects.

## License / copyright

See `LICENSE` at repo root. The shim itself is original code. It does NOT
redistribute the Widevine CE CDM, OpenCDM, or Thunder — only the OpenCDM
C API declarations (reconstructed from public WPE WebKit 2.42.5 source) and
the shim's own implementation.
