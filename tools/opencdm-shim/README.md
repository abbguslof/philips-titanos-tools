# opencdm-shim — Thunder/OpenCDM bridge over the stock Widevine CE CDM

A small `libocdm.so.0` that makes WPE WebKit's ENABLE_THUNDER=ON EME path
usable with the TV's existing Widevine CE CDM 16.3/16.4 TA (Philips TPN256E,
Novatek NT72690). No Thunder framework, no OpenCDM upstream library.

The library name is `ocdm` (not `thunder`) because that's what WPE's
`Source/cmake/FindThunder.cmake` searches for (`find_library(... NAMES ocdm)`);
`thunder` is only the pkg-config module name (`pkg_check_modules(PC_THUNDER
QUIET thunder)`), matching upstream Thunder/OpenCDM naming.

The shim:

- Exports the ~15 `opencdm_*` C symbols WPE WebKit 2.42.5 expects
  (`CDMThunder.{h,cpp}`, `CDMProxyThunder.{h,cpp}`, `WebKitThunderDecryptorGStreamer.cpp`,
  `CDMOpenCDMTypes.h`).
- Loads `libwvsrvapi.so` + `libwidevine_ce_cdm_shared.so` lazily.
- Calls `Cdm::initialize` (slot not in vtable; static), `WV_Platform_SetUUID`,
  `Cdm::create`, then dispatches via the real vtable: `isProvisioned`=9,
  `getProvisioningRequest`=10, `handleProvisioningResponse`=11,
  `createSession`=18, `generateRequest`=19 (counted with ITimerClient's
  inherited `onTimerExpired` at vt[0] and `~Cdm` at vt[1..2]).
- Marshals into the stock CDM's `std::string` ABI (libstdc++ 12.x small-string
  optimisation; TV libstdc++.so.6.0.30 matches Buildroot GCC 12.3).
- Does NOT bypass, modify, or weaken the Widevine protection. It drives the
  TV's already-provisioned CDM through its own public API — the same path
  the stock Opera browser uses.

## Files

- `open_cdm.h` — API declarations (global-scope C) per WPE 2.42.5 expectations
- `open_cdm_adapter.h` — `opencdm_gstreamer_session_decrypt` entry point
- `libThunder.cpp` — OpenCDM state machine: system, session, refcounting,
  provisioning-aware session_update
- `widevine_cdm.{h,cpp}` — Widevine CDM lifecycle via dlopen + hand-rolled
  Itanium-ABI vtables for `IStorage`, `IClock`, `ITimer`, `IEventListener`
  (destructor slots at END, methods first per Itanium declaration-order rule)
- `test_shim.cpp` — standalone driver that exercises every opencdm_* function
- `libThunder.ver` — linker version script, exports only the OpenCDM surface
- `thunder.pc.in` — pkg-config template for `FindThunder.cmake` in WPE's build
- `build.sh` — Buildroot cross-compile

## Build

```sh
./build.sh
```

Requires Buildroot 2023.02.11 toolchain under
`wpe-build/buildroot-2023.02/output/host/`. Produces `libThunder.so.1.0.0`
(+ SONAME symlinks) with max GLIBC_2.34 / GLIBCXX_3.4.29, under 50 KB, and a
`test_shim` driver.

## Run (standalone, TV)

```sh
LD_LIBRARY_PATH=<shim-dir>:/mtd_apexe/board/com.nvt.opera/lib:/mtd_apexe/board/lib:<wpe-pkg>/usr/lib \
THUNDER_SHIM_LOG=1 \
THUNDER_WV_STORAGE=/mtd_rwarea/thunder-widevine-store \
./test_shim
```

Env overrides:

- `THUNDER_WVSRV_PATH` — `libwvsrvapi.so` path (default `/mtd_apexe/board/lib/libwvsrvapi.so`)
- `THUNDER_CDM_PATH` — `libwidevine_ce_cdm_shared.so` path (default same dir)
- `THUNDER_WV_UUID` — 32-char hex TA UUID (default `983e58f1f5ffac4789a1d73fb968f740`, nvtsvppr40)
- `THUNDER_WV_STORAGE` — persistent dir for the CDM's own files (usage table, device cert after provisioning)
- `THUNDER_SHIM_LOG` — unset to silence `[Thunder]` prints
- `THUNDER_SHIM_LOG_FILE` — redirect shim log to a file instead of stderr

Expected output on a fresh board (no device cert yet):

```
[Thunder] is_type_supported(com.widevine.alpha) = 0
[wv] version = 16.3.0
[wv] Cdm::initialize = 0
[wv] WV_Platform_SetUUID(983e58f1f5ffac4789a1d73fb968f740) ok
[wv] Cdm::create = <ptr>
[Thunder] construct_session(...)
[INFO:cdm_engine.cpp(114):OpenSession] Opening session
[WV16] Get Key type EN_DRM_KEY_WIDEVINE_40 !!! key size->(464)
[DEBUG:crypto_session.cpp(312):Init] OEMCrypto version: 16.0
[VERBOSE:crypto_session.cpp(1110):PrepareAndSignProvisioningRequest] ...
[wv] Cdm::getProvisioningRequest = 0 len=1139
[Thunder] process_challenge idt=cenc len=1146
```

The `len=1146` includes a 7-byte `"3:Type:"` prefix marking the payload as
`MediaKeyMessageType::IndividualizationRequest` per WPE's
`ParsedResponseMessage` parser.

## Where it's wired now and what's still TODO

| OpenCDM function | Status |
| --- | --- |
| `opencdm_is_type_supported` | Done — returns `ERROR_NONE` for `com.widevine.alpha` only |
| `opencdm_create_system` / `_destruct_system` | Done — lazy Widevine lifecycle |
| `opencdm_system_supports_server_certificate` | Done (returns true; `setServiceCertificate` TODO) |
| `opencdm_system_set_server_certificate` | Stub — TODO: `Cdm::setServiceCertificate(kAllServices, bytes)` |
| `opencdm_construct_session` | Done — `createSession` + `generateRequest`, or `getProvisioningRequest` on 101 |
| `opencdm_session_update` | Partial — routes to `handleProvisioningResponse` when provisioning; TODO: `Cdm::update` for the normal license path |
| `opencdm_session_status` | Stub — returns `StatusPending`; TODO: `Cdm::getKeyStatuses` |
| `opencdm_gstreamer_session_decrypt` | Not wired — TODO: `Cdm::decrypt` with CENC subsample layout |
| `opencdm_session_load/close/remove` | Stubs |

The existing EME-smoke (challenge emission) fully exercises the lifecycle;
the next wave (`Cdm::update`, `getKeyStatuses`, `decrypt`) rounds out
playback of encrypted content.

## Provisioning path

On a fresh board the first `createSession` returns `101 kNeedsDeviceCertificate`
(recoverable per `cdm.h:83`). The shim auto-promotes:

1. Calls `getProvisioningRequest` (slot 10) — stock CDM returns ~1.1 KB signed
   blob. Verified on the author's unit.
2. Emits the blob to the application layer via `process_challenge_callback`
   with a `"3:Type:"` prefix so WPE's parser treats it as
   `IndividualizationRequest` rather than `LicenseRequest`.
3. On the next `opencdm_session_update` call, the shim routes the response
   to `handleProvisioningResponse` (slot 11). On success it transparently
   retries `createSession` + `generateRequest` so the application sees one
   extra challenge round-trip and then normal license traffic.

**Known limitation**: most EME players route every message to the LICENCE
server. A production integration should either:

- Handle provisioning **inside the shim**: when `createSession` returns 101,
  the shim POSTs the request to Google's provisioning endpoint itself (via
  libsoup — already in the TV runtime) and calls `handleProvisioningResponse`
  before returning to the application. Follow-up work.
- Or, for Shaka-only smoke tests, set
  `drm.advanced['com.widevine.alpha'].individualizationServer`.

## ABI gotchas documented here so nobody rediscovers them

1. **Interface vtable layout**: `~Dtor()` is declared LAST in every interface
   in `cdm_v16.3/cdm.h`. Itanium C++ ABI places virtual methods in
   declaration order, so D1/D0 sit at the END of the vtable — NOT at the
   top right after typeinfo. The hand-rolled `IStorage`/`IClock`/`ITimer`/
   `IEventListener` tables in `widevine_cdm.cpp` follow the real header
   order. A `{to, ti, D1, D0, methods…}` layout shifts every method call by
   two slots; because `nop_dtor` leaves a nonzero in r0 which reads as
   `true`, the symptoms look like "it works" until the first out-param
   method (which gets a garbage pointer).

2. **Interface pointer lifetime**: `Cdm::initialize` keeps the `IStorage`,
   `IClock`, `ITimer` pointers process-wide (static engine state);
   `Cdm::create` keeps the listener + storage pointers in the `Cdm`. Any
   of those objects must live for the lifetime of the CDM. Stack locals →
   `Cdm::createSession` eventually dereferences a dangling vptr → SIGSEGV
   deep inside `CdmEngine::OpenSession`. The shim keeps them in `static`
   module-scope storage.

3. **Cdm vtable slot numbers (16.3)**: `Cdm` derives from `ITimerClient`
   (one inherited virtual: `onTimerExpired` → vt[0]). `~Cdm` takes vt[1..2].
   The 15 setService/get*/is*/handle*/remove*/list*/delete*/getStatus*
   methods are vt[3..17]. Then: `createSession`=18, `generateRequest`=19,
   `load`=20, `update`=21, `loadEmbeddedKeys`=22, `getExpiration`=23,
   `getKeyStatuses`=24, `getKeyAllowedUsages(session_id)`=25,
   `getKeyAllowedUsages(key_id)`=26, `close`=27, …

4. **`std::string` ABI**: Buildroot GCC 12.3 → libstdc++ 12.3, max
   GLIBCXX_3.4.30; TV's `/usr/lib/libstdc++.so.6.0.30` provides the same
   max; Widevine CE CDM 16.3 was built against the same. SSO layout is
   `{char* dataplus; size_t length; union { char local[16]; size_t
   capacity_excluding_nul; }}`. The hand-rolled `stdstr_t` matches this
   exactly (stores capacity excluding the NUL, per libstdc++, not n+1).

## License / copyright

See `LICENSE` at repo root. The shim itself is original code. It does NOT
redistribute the Widevine CE CDM, OpenCDM, or Thunder — only the OpenCDM
C API headers (reconstructed from public WPE WebKit 2.42.5 source) and the
shim's own implementation.
