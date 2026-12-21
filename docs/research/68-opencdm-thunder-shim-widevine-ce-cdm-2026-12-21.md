# 68 — OpenCDM / Thunder shim over the stock Widevine CE CDM on TPN256E

Date: 2026-12-21
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS,
kernel `6.1.124-gd063554eebf5-ab6`, userspace 32-bit armhf glibc 2.36
(`libstdc++ GLIBCXX_3.4.30`). All findings from the author's own unit under
authorized research. No keys, certificates, or device identifiers are
reproduced here (ADR 0001/0004/0007).

Status: **PARTIAL — standalone shim verified**. `libocdm.so.0` (the
OpenCDM / Thunder C API expected by WPE WebKit 2.42.5) is implemented and
emits a real 1139-byte signed Widevine provisioning request from the stock
CE CDM 16.3/16.4 through the OpenCDM entry points. The WPE WebKit rebuild
with `ENABLE_ENCRYPTED_MEDIA=ON + ENABLE_THUNDER=ON` linking against the
shim, and an end-to-end EME smoke page, are the outstanding next milestones
([PR #32](https://github.com/abbguslof/philips-titanos-tools/pull/32)'s
Buildroot recipe will carry the EME rebuild variant).

## 1. Verdict

A WPE WebKit 2.42.5 ENABLE_THUNDER=ON build can be wired to the TV's
already-provisioned Widevine CE CDM 16.3/16.4 TA via a ~550-line C++ shim
exporting the OpenCDM C API. No Thunder framework and no OpenCDM upstream
library are installed; the shim stands in for both.

The shim:

- Does NOT bypass, modify, or weaken Widevine content protection.
- Drives the stock CDM through its own public `widevine::Cdm` C++ API —
  the same path the stock Opera browser uses on this TV.
- Requires the device to be provisioned (initial `createSession` returns
  `kNeedsDeviceCertificate = 101` on a fresh board). Provisioning is the
  application layer's job to drive through the OpenCDM
  `IndividualizationRequest` message type, OR — per follow-up work — the
  shim itself can POST the request to Google's provisioning endpoint.

Companion repo artifacts in `tools/opencdm-shim/`.

## 2. API surface the shim exports

Derived from WPE WebKit 2.42.5 source (`Source/WebCore/platform/graphics/`
`gstreamer/eme/CDMThunder.{h,cpp}`, `CDMProxyThunder.{h,cpp}`,
`WebKitThunderDecryptorGStreamer.cpp`, `CDMOpenCDMTypes.h`). Exactly 15
C symbols plus one GStreamer-aware entry from `open_cdm_adapter.h`:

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

## 3. Widevine CDM vtable layout (peer-verified from both 16.3 and 16.4)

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

- **WPE rebuild with THUNDER on.** Headers + `libocdm.so.0` + `thunder.pc`
  must be staged into Buildroot sysroot, then `WPEWEBKIT_CONF_OPTS +=
  -DENABLE_ENCRYPTED_MEDIA=ON -DENABLE_THUNDER=ON`. Companion [PR #32](https://github.com/abbguslof/philips-titanos-tools/pull/32)
  will carry an EME-variant defconfig.

- **EME smoke in WPE.** `navigator.requestMediaKeySystemAccess(
  "com.widevine.alpha", …)` followed by `MediaKeySession.update()` on a
  Shaka Player test stream. Needs real network to Google's provisioning
  service (or a local stub that proxies a cached provisioning response).

- **Shim-internal provisioning.** EME players route every message to the
  LICENSE server; a license proxy will reject a 1139-byte provisioning
  blob. The clean solution is to POST to Google's provisioning endpoint
  from inside the shim (libsoup-2.4 is already in the TV runtime) and
  hide the round-trip from the application. Design doc in
  `tools/opencdm-shim/README.md` §Provisioning path.

- **`Cdm::update` + `getKeyStatuses` + `decrypt`.** The shim's
  `session_update` stub currently just signals `keys_updated_callback`;
  real license delivery needs vt[21] (`update`), vt[24] (`getKeyStatuses`),
  and the GStreamer-side vt[?] (`decrypt`) with CENC subsample decode.

- **`setServiceCertificate`** (vt[3]) when the application supplies one.

## 8. Credits

Peer session binary-RE'd both the 16.3 and 16.4 CDM vtables, confirming
slot 18/19 for createSession/generateRequest from the raw
`_ZTVN8widevine12_GLOBAL__N_17CdmImplE` tables. Review-a7 identified
the dangling-callback-object SIGSEGV and the vtable destructor slot
mislayout in one pass. The M1 CDM harness (`m1-cdm-harness-p6.c` in the
author's local tree) provided the dlopen + manual-vtable recipe that
became the shim's `widevine_cdm.cpp` core.
