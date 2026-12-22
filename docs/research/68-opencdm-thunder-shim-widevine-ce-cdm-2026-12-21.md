# 68 — OpenCDM / Thunder shim over the stock Widevine CE CDM on TPN256E

Date: 2026-12-21
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS,
kernel `6.1.124-gd063554eebf5-ab6`, userspace 32-bit armhf glibc 2.36
(`libstdc++ GLIBCXX_3.4.30`). All findings from the author's own unit under
authorized research. No keys, certificates, or device identifiers are
reproduced here (ADR 0001/0004/0007).

Status: **REPORTED** (live-reproduced on the author's unit; not independently
reproduced by this repo's maintainer). EME works on the software-decode path.
`libocdm.so.0` (the OpenCDM / Thunder C API expected by WPE WebKit 2.42.5)
drives the stock CE CDM 16.3 through provisioning, licence exchange, and
decryption. On the author's unit on 2026-12-21, inside a WPE WebView, a
Widevine test stream (Shaka's Angel One, VP9/WebM, 144p) was licensed through
Shaka's test proxy. All five keys reported `usable` to JavaScript, and
GStreamer's `vp9dec` decoded the output of `Cdm::decrypt`. Section 9 has the
run and its limits (audio, H.264, the secure video path). Sections 1 to 8
cover the standalone bring-up that preceded it.

## 1. Verdict

A WPE WebKit 2.42.5 ENABLE_THUNDER=ON build can be wired to the TV's
already-provisioned Widevine CE CDM 16.3/16.4 TA via a C++ shim of about 1,700 lines
exporting the OpenCDM C API. No Thunder framework and no OpenCDM upstream
library are installed; the shim stands in for both.

The shim:

- Does NOT bypass, modify, or weaken Widevine content protection.
- Drives the stock CDM through its own public `widevine::Cdm` C++ API —
  the same path the stock Opera browser uses on this TV.
- Needs a device certificate per CDM storage directory (the first
  `createSession` returns `kNeedsDeviceCertificate = 101`). The shim
  fetches it itself with one HTTPS POST to the provisioning service; it can
  instead hand the request to the page as an `IndividualizationRequest`
  message (section 9.2).

The implementation and standalone test tools live in
[`tools/opencdm-shim/`](https://github.com/abbguslof/philips-titanos-tools/tree/main/tools/opencdm-shim).

## 2. API surface the shim exports

Derived from WPE WebKit 2.42.5 source (`Source/WebCore/platform/graphics/`
`gstreamer/eme/CDMThunder.{h,cpp}`, `CDMProxyThunder.{h,cpp}`,
`WebKitThunderDecryptorGStreamer.cpp`, `CDMOpenCDMTypes.h`). Exactly 15
C symbols: 14 from `open_cdm.h` and one GStreamer-aware entry from
`open_cdm_adapter.h`:

```
OpenCDMError  opencdm_is_type_supported(const char* ks, const char* mime)
OpenCDMSystem* opencdm_create_system(const char* ks)
OpenCDMError  opencdm_destruct_system(OpenCDMSystem*)
bool          opencdm_system_supports_server_certificate(OpenCDMSystem*)
OpenCDMError  opencdm_system_set_server_certificate(OpenCDMSystem*, uint8_t*, uint32_t)
OpenCDMError  opencdm_construct_session(OpenCDMSystem*, LicenseType, const char* idType,
                                         const uint8_t* initData, uint32_t initLen,
                                         const uint8_t* cdmData, uint32_t cdmLen,
                                         OpenCDMSessionCallbacks*, void* user,
                                         OpenCDMSession** out)
OpenCDMSession* opencdm_get_system_session(OpenCDMSystem*, const uint8_t* keyID, uint32_t, uint32_t)
OpenCDMError  opencdm_destruct_session(OpenCDMSession*)
const char*   opencdm_session_id(OpenCDMSession*)
OpenCDMError  opencdm_session_update(OpenCDMSession*, const uint8_t*, uint32_t)
OpenCDMError  opencdm_session_load(OpenCDMSession*)
OpenCDMError  opencdm_session_close(OpenCDMSession*)
OpenCDMError  opencdm_session_remove(OpenCDMSession*)
KeyStatus     opencdm_session_status(OpenCDMSession*, const uint8_t*, uint32_t)
OpenCDMError  opencdm_gstreamer_session_decrypt(OpenCDMSession*, GstBuffer*, GstBuffer*,
                                                 uint32_t, GstBuffer*, GstBuffer*, uint32_t)
```

`LicenseType`, `KeyStatus`, `OpenCDMError`, and `OpenCDMSessionCallbacks`
are declared at global C scope (WPE does `using ThunderKeyStatus =
::KeyStatus;` etc. — these names must resolve at translation-unit scope).

Build-side: `thunder.pc` for WPE's `FindThunder.cmake` + a version-scripted
`libocdm.so.0` that exports only the OpenCDM surface. WPE's
`Source/cmake/FindThunder.cmake` looks for the library via
`find_library(THUNDER_LIBRARY NAMES ocdm)` (the library name is `ocdm`;
`thunder` is only the pkg-config module name — matches upstream
Thunder / OpenCDM naming). The shim's ELF SONAME is `libocdm.so.0`.

## 3. Widevine CDM vtable layout (verified from both 16.3 and 16.4)

The `widevine::Cdm` abstract class in `cdm_v16.3/cdm.h` derives from
`ITimerClient` (one inherited virtual `onTimerExpired`). The Itanium C++
ABI vtable therefore starts with the inherited slot, then the two `~Cdm`
destructor entries, then class-declared virtual methods in header order:

| Slot | Method | Used by shim |
| --- | --- | --- |
| 0 | `ITimerClient::onTimerExpired` (inherited) | no |
| 1 | `~Cdm` (D1 complete) | no |
| 2 | `~Cdm` (D0 deleting) | no |
| 3 | `setServiceCertificate` | TODO |
| 4 | `getServiceCertificateRequest(std::string*)` | no |
| 5 | `parseAndLoadServiceCertificateResponse` | no |
| 6 | `getRobustnessLevel` | no |
| 7 | `getResourceRatingTier` | no |
| 8 | `getOemCryptoBuildInfo` | no |
| 9 | `isProvisioned` | yes |
| 10 | `getProvisioningRequest(std::string*)` | yes |
| 11 | `handleProvisioningResponse(const std::string&)` | yes |
| 12 | `removeProvisioning` | no |
| 13–16 | `listStoredLicenses` … `deleteAllUsageRecords` | no |
| 17 | `getStatusForHdcpVersion` | no |
| 18 | **`createSession(SessionType, std::string*)`** | yes |
| 19 | **`generateRequest(const std::string&, InitDataType, const std::string&)`** | yes |
| 20–… | `load`, `update`, `loadEmbeddedKeys`, `getExpiration`, `getKeyStatuses`, … | TODO |

Peer disassembled the `_ZTVN8widevine12_GLOBAL__N_17CdmImplE` vtable
symbol in both 16.3 (NVT copy, `/mtd_apexe/board/com.nvt.opera/lib/`) and
16.4 (TPV board copy, `/mtd_apexe/board/lib/`) and confirmed the same
layout for slots 0–24. The Thumb/ARM function-pointer encoding (low bit
set on Thumb) was accounted for.

## 4. Interface vtables that the shim passes INTO the CDM

`Cdm::initialize(SecureOutputType, const ClientInfo&, IStorage*, IClock*,
ITimer*, LogLevel)` stores the storage/clock/timer pointers in
process-wide static CDM engine state. `Cdm::create(IEventListener*,
IStorage*, bool privacy)` stores the listener+storage pointers in the
`Cdm`. **All four objects must live for the lifetime of the CDM.**

Each interface's vtable, per the Itanium ABI declaration-order rule,
places virtual methods in the order they are declared in the header. In
`cdm_v16.3/cdm.h` every interface declares its destructor **last**, so
the D1/D0 slots sit at the END of the vtable:

- `IEventListener`: `onMessage`, `onKeyStatusesChange`, `onRemoveComplete`,
  D1, D0
- `IStorage`: `read`, `write`, `exists`, `remove`, `size`, `list`, D1, D0
- `IClock`: `now`, D1, D0
- `ITimer`: `setTimeout`, `cancel`, D1, D0

A `{to, ti, D1, D0, methods…}` layout (as in the M1 CDM harness) shifts
every virtual call by two slots. Because `nop_dtor` returns a nonzero in
r0 that reads as `true` for bool-returning methods, the misroute looks
like "it works" until the first out-param method trips over a garbage
pointer. Fixing this layout, combined with keeping the interface objects
static (see §5), was what made `Cdm::createSession` stop crashing inside
`CdmEngine::OpenSession`.

## 5. The two bugs that gated the bring-up

### 5.1 Dangling callback objects

```cpp
// Earlier (buggy):
int wv_global_init(…) {
    Obj stg_obj = { &stg_vt + 8 };   // STACK local
    Obj clk_obj = { &clk_vt + 8 };
    Obj tmr_obj = { &tmr_vt + 8 };
    Obj evt_obj = { &evt_vt + 8 };
    init(…, &stg_obj, &clk_obj, &tmr_obj, …);
    g_cdm = create(&evt_obj, &stg_obj, 0);
    return 0;
}    // ← stack frame gone, CDM still holds the pointers
```

`Cdm::createSession` eventually dereferenced vtables through those
dangling pointers and hit SIGSEGV. Fix: `static Obj stg_obj = { … };`
(process-lifetime). Same for the rest.

### 5.2 Vtable destructor slot placement

See §4. Fixed by matching the actual declaration order.

## 6. Verified end-to-end run

After both fixes, with the shim loaded, M1-recipe UUID and a fresh
`THUNDER_WV_STORAGE` dir, on the author's unit:

```
[Thunder] is_type_supported(ks=com.widevine.alpha) = 0
[wv] version = 16.3.0
[wv] Cdm::initialize = 0
[WV_Platform_SetUUID]uuid:f1583e98-fff5-47ac-89a1d73fb968f740
[wv] WV_Platform_SetUUID(983e58f1f5ffac4789a1d73fb968f740) ok
[wv] Cdm::create = 0x7792c0
[Thunder] widevine init rc=0, available=1
[Thunder] construct_session(sys=…, lt=0, idType=cenc, idLen=32, cdmLen=0)
[INFO:cdm_engine.cpp(114):OpenSession] Opening session
[VERBOSE:crypto_session.cpp(273):Init] Initializing crypto session
[WV16] Get Key type EN_DRM_KEY_WIDEVINE_40 !!! key size->(464)
[DEBUG:crypto_session.cpp(312):Init] OEMCrypto version (default security level): 16.0
[DEBUG:crypto_session.cpp(321):Init] OEMCrypto version (L3 security level): 16.0
[VERBOSE:crypto_session.cpp(1110):PrepareAndSignProvisioningRequest] id = 9
[wv-stg] write("usgtable.bin", 142 B) -> OK
[wv-stg] read("usgtable.bin") -> FOUND
[wv-stg] write("usgtable.bin", 170 B) -> OK
[wv] Cdm::getProvisioningRequest = 0 len=1139
[Thunder] Cdm::getProvisioningRequest rc=0 len=1139
[cb] process_challenge idt=cenc len=1146
[4] construct_session rc=0 sess=…
```

1139 bytes of signed Widevine provisioning challenge emitted. The
7-byte difference (1146 vs 1139) is the `"3:Type:"` prefix the shim
prepends to mark the message as `IndividualizationRequest` per WPE's
`ParsedResponseMessage` parser.

## 7. Known gaps / TODO

Everything this section listed at the standalone stage (the WPE rebuild,
the EME smoke page, shim-internal provisioning, `update`, `getKeyStatuses`,
`decrypt`, `setServiceCertificate`) is done; see section 9. What remains is
listed in section 9.7.

## 8. Credits

An independent binary review disassembled the 16.3 and 16.4 CDM vtables and
confirmed slot 18 for `createSession` and slot 19 for `generateRequest` in the
raw `_ZTVN8widevine12_GLOBAL__N_17CdmImplE` tables. The same review found the
dangling callback-object SIGSEGV and the misplaced vtable destructor slots.
Earlier standalone CDM probing supplied the dlopen and manual-vtable recipe
that became the core of `widevine_cdm.cpp`.

## 9. End-to-end EME in WPE WebKit (2026-12-21, later the same day)

### 9.1 What WPE needs before a page reaches the shim

Three separate things each produced a `NotSupportedError` or a silent
failure, and none of them was in the shim:

1. **Permission request.** `requestMediaKeySystemAccess` first sends a
   `WebKitMediaKeySystemPermissionRequest` to the embedder. WebKit's default
   `permission-request` handler denies everything except pointer lock, so
   the promise rejects with `NotSupportedError`. The embedder has to connect
   the signal, allow that request type and return TRUE. The shim log is
   misleading while this is wrong: when the denied request object is
   destroyed WebKit still runs its allow-continuation, so the log shows the
   key-system probes, `create_system` and `destruct_system` exactly as if
   the configuration had been evaluated and rejected.
2. **Capabilities.** A configuration with neither audio nor video
   capabilities is `NotSupportedError` by specification. A "minimal"
   diagnostic configuration of just `initDataTypes` therefore proves nothing.
3. **Init data.** WebKit validates a `cenc` PSSH box before the CDM sees it.
   A box whose size fields do not match its length is a `TypeError` from
   `generateRequest`.

A fourth is a build gap rather than an API one: the Buildroot recipe has no
`glib-networking` (`BR2_PACKAGE_LIBSOUP_SSL` unset), so this WPE cannot load
any `https://` URL. Every licence server is HTTPS. For the first runs the
page posted its licence request to a LAN relay that forwarded it to the
test proxy; the same relay passed the media through.

The gap was then closed in the runtime on the TV: glib-networking 2.70.1
with GnuTLS 3.8.3 (plus nettle, libunistring and p11-kit) built in the same
Buildroot tree, and the playback repeated with the page talking to the
licence proxy and the media host directly over HTTPS. Two details were
needed. The firmware ships its own `libgnutls.so.30` in a directory that
precedes the runtime on the harness's library path, so the GIO module got
an RPATH pointing at the runtime's copy. And GnuTLS's default trust store
was set to the Mozilla bundle the firmware keeps on its read-only
partition (`/mtd_apexe/board/bin/cacert.pem`, data from February 2026);
the copy under `/etc/ssl` is from 2023 and sits in a world-writable
directory. With that in place a valid site loads, and test hosts with an
expired, a wrong-host and a self-signed certificate are each refused with
"Unacceptable TLS certificate".

### 9.2 Provisioning inside the shim

The CDM header calls this direct individualization and leaves it to the
host. On `createSession` → 101 the shim asks the CDM for a provisioning
request (base64url text, about 1.1 KB), POSTs it to the provisioning
endpoint with the request in the `signedRequest` query parameter and an
empty body, and gives the JSON response to `handleProvisioningResponse`.
The CDM then wrote a 2.8 KB `cert.bin` into the shim's storage directory
and the retried `createSession` succeeded. Later runs find the certificate
and skip all of this.

- The HTTPS client is the firmware's own `libcurl.so.4` (8.8.0, OpenSSL 3,
  c-ares), loaded with `dlopen` and driven through its easy interface with
  the stock CA bundle and verification on. libsoup was the plan, but it has
  no TLS in this build (9.1).
- The endpoint URL is not in the shim. The CE API drops the default URL the
  CDM core returns, so the shim reads it out of the loaded CDM library's
  read-only data.
- The shim writes only inside its own storage directory; the stock
  browser's Widevine storage is elsewhere.

### 9.3 Licence exchange and key statuses

`generateRequest` raises the licence request synchronously through the
event listener (2164 bytes for the test PSSH). The shim prefixes it
`0:Type:` and passes it to WPE's challenge callback; the page receives a
`license-request` message. The 1657-byte licence from the test proxy went
into `Cdm::update` (0 = success), the CDM raised `onKeyStatusesChange`, and
`getKeyStatuses` returned five keys, all usable. The shim reports each key
through `key_update_callback` and closes with `keys_updated_callback`; WPE
then resolved the page's `update()` and fired `keystatuseschange` with five
`usable` entries.

`getKeyStatuses` fills a `std::map<std::string, KeyStatus>`. The shim passes
a real `std::map<std::string, int>`: the enum is int-sized on this ABI and
both sides run on the one libstdc++ in the process.

### 9.4 Decryption

WPE's `webkitthunderdecrypt` element calls
`opencdm_gstreamer_session_decrypt` once per sample with the data, IV, key
id and subsample buffers; the cipher mode and `cbcs` pattern are read from
the protection meta WPE leaves on the buffer during the call. The shim
builds one single-sample `DecryptionBatch` with `is_secure = false` and
calls `decrypt(session_id, batch)` (vtable slot 31). The vendor library's
own trace showed about 266 such calls in a 40 second run, none failing;
`vp9dec` decoded the result and playback advanced past 15 seconds of media.

Two things this establishes for the platform:

- Decrypting to ordinary memory is allowed at this device's security level
  when the licence permits it, even though the CDM is initialised for
  opaque secure handles.
- The whole CDM surface the shim uses is reachable from a process that is
  not the stock browser, with the trusted-application UUID from section 3.

The playback in that run stalls for three seconds out of every six. That is
the test harness toggling view visibility on a three second timer (left
over from the M3.3 compositor work), which pauses a muted autoplaying
video. It is not a decryption effect.

### 9.5 Verified vtable

The `CdmImpl` vtable in the live 16.3 binary was dumped and each entry
matched against the binary's own symbol table. The 42 slots the header
declares (0 to 41) follow its declaration order. Beyond the slots in
section 3:
`setServiceCertificate`=3, `load`=20, `remove`=28, `forceRemove`=29,
`decrypt(batch)`=30, `decrypt(session_id, batch)`=31,
`setVideoResolution`=40, `getMetrics`=41. Slot 3 was also exercised: garbage
input is rejected by the CDM's own `setServiceCertificate` with its
"invalid service certificate" log line.

Two numbering traps against OpenCDM: the CDM's session types are 0
temporary, 1 persistent licence, 2 persistent usage record (OpenCDM swaps
the last two), and its `ClientInfo` fields are product, company, device,
model, architecture, build in that order.

### 9.6 Both CDM builds, and the review pass

The firmware carries two builds of the CDM with different companion
libraries: 16.4.0 with an 84 KB `libwvsrvapi.so` in `/mtd_apexe/board/lib`,
and 16.3.0 with a 300 KB one in the NVT browser package. The run above used
16.3.0. Both were then put through the standalone driver and the full
encrypted playback, with the same result and the same device certificate.
The first 44 vtable slots of the two `CdmImpl` tables carry identical
signatures. The shim defaults to the 16.4.0 pair.

An independent review of the shim found no deadlock or use-after-free in
it. What it did find and what changed as a result:

- Key statuses could be announced out of order by two threads; reads now
  carry a generation number and a stale announcement is dropped.
- The storage callbacks trusted `ftell` and wrote in place; they now check
  the file, bound the read, and replace files atomically.
- `opencdm_get_system_session` ignored which `OpenCDMSystem` asked; it now
  only returns that system's sessions.
- The test harness allowed every permission request; it now allows the
  media-key-system request and denies the rest.
- Two defects in WPE 2.42.5's own Thunder glue, outside the shim. The WPE
  2.42.5 recipe patches both
  (`tools/wpe-build/patches/wpewebkit/0004-CDMThunder-check-the-load-failure-message-for-null.patch`
  and `0005-CDMThunder-close-the-OpenCDM-session-with-its-owner.patch`); the
  2.52.6 recipe carries the session-lifetime fix.

### 9.7 Not covered

- **HTTPS/TLS in the Buildroot recipe.** The runtime on the TV has it (9.1).
  Both Buildroot defconfigs now set `BR2_PACKAGE_LIBSOUP_SSL=y` and patch
  GnuTLS to use the firmware CA bundle; see the
  [WPE WebKit Buildroot guide](../guides/wpe-webkit-buildroot.md).
- **Audio, H.264, HEVC.** Only VP9 video was played. The initial 2.42.5
  tarball's `gst-libav` did not load (note 70), so there was no H.264 decoder
  in that harness.
- **The secure video path.** Content whose licence requires it cannot use a
  software decoder; that needs the TV's hardware decoder and secure buffers.
- **Privacy mode.** The CDM is created without it, so licence requests
  carry the client identification unencrypted to the licence service.
- **Licence renewal and expiry.** The host timer the CDM uses for both is
  implemented and was seen to fire, but no renewal message has been observed.
- **Persistent sessions**, `cbcs` content, and a real service's licence
  policy.
- **Presentation.** The harness counts the frames WPE exports; it does not
  put them on the panel.
- **Side effects on the stock browser's CDM.** Both CDM instances sit on
  one OEMCrypto. The shim's instance created its own usage-table header on
  first use; whether that disturbs the stock instance's usage table was not
  checked. Streaming licences do not depend on usage tables.
