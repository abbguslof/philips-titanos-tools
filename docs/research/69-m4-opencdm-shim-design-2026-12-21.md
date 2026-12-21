# M4 OpenCDM (Thunder) shim design — WPE WebKit EME over stock Widevine CDM

Date: 2026-12-21
Status: design note, pre-implementation
Related: `research/nbrowser-capability-inventory-2026-12-18.md` (§23.4 EME note),
`research/b3-implementation-plan-2026-12-20.md`, `m1-cdm-harness/m1-cdm-harness-p6.c`

## 1. Why a shim is needed

WPE WebKit 2.42 has only one EME implementation: `ENABLE_ENCRYPTED_MEDIA` +
`ENABLE_THUNDER` -> `Source/WebCore/platform/graphics/gstreamer/eme/CDMFactoryGStreamer.cpp`
registers `CDMFactoryThunder`. Without `ENABLE_THUNDER`, `platformRegisterFactories()` registers
no CDM at all, so `ENABLE_ENCRYPTED_MEDIA=ON` alone is useless.

The TV has no Thunder/OpenCDM library. It has the stock Widevine CE CDM, already proven callable
from an ARMv7 standalone binary (M1/M1.5):

- `/mtd_apexe/board/lib/libwidevine_ce_cdm_shared.so` (16.4.0, board copy; TPV resolution)
- `/mtd_apexe/board/com.nvt.opera/lib/libwidevine_ce_cdm_shared.so` (16.3.0)
- `/mtd_apexe/board/lib/libwvsrvapi.so` (TA UUID selection via `WV_Platform_SetUUID`)
- `/tkconfig/WideVine06.dat` / `WideVine01.dat` (device keys; see M1 report)
- exports `widevine::Cdm::{version,initialize,create}`; virtual CDM methods via C++ vtable
  (M1 harness located `createSession` at vtable slot 18, `generateRequest` slot 19 using a
  manual Itanium ABI/libstdc++ SSO layout in pure C).

So the M4 bridge is a small `libThunder.so` implementing the OpenCDM C API that WPE 2.42
compiles against, forwarding to the stock Widevine CDM. No WPE source patch needed if the
OpenCDM headers and library match WPE's expectations.

## 2. Build integration

WPE's `Source/cmake/FindThunder.cmake` does:

- `pkg_check_modules(PC_THUNDER QUIET thunder)` (package name `thunder`)
- `find_path(THUNDER_INCLUDE_DIR ... open_cdm.h)` (expects `<open_cdm.h>` and
  `<open_cdm_adapter.h>` in include dir)
- `find_library(THUNDER_LIBRARY NAMES ocdm HINTS ${PC_THUNDER_LIBDIR} ...)` / `THUNDER_FOUND`
  (verified in source: it searches `libocdm`, **not** `libThunder`; provide a
  `libocdm.so -> libThunder.so.1.0.0` symlink in sysroot/target `/usr/lib` or a
  `-locdm` SONAME/alias)

then `OptionsWPE.cmake:315`: `if (ENABLE_ENCRYPTED_MEDIA AND ENABLE_THUNDER)
find_package(Thunder REQUIRED)`; `CDMThunder.h` includes
`CDMOpenCDMTypes.h` -> `<open_cdm.h>`; `CDMProxyThunder.cpp` includes `<open_cdm_adapter.h>`.

Build steps for the third WPE build (verified 2026-12-21):
1. Build the latest shim (PR #33 `tools/opencdm-shim` `build.sh`; produces
   `libThunder.so.1.0.0`, headers, `thunder.pc.in`), then run
   `tools/wpe-build/stage-opencdm-shim.sh SHIM_DIR BUILDROOT_DIR`. It installs
   `open_cdm.h`, `open_cdm_adapter.h`, `thunder.pc`, `libThunder.so*` into sysroot and
   target `/usr/{include,lib}`, plus the `libocdm.so -> libThunder.so.1.0.0` symlink.
2. Apply `tools/wpe-build/patches/buildroot/0002-package-wpewebkit-enable-eme-thunder.patch`
   (adds `WPEWEBKIT_CONF_OPTS += -DENABLE_ENCRYPTED_MEDIA=ON -DENABLE_THUNDER=ON`) or pass
   `--eme SHIM_DIR` to `tools/wpe-build/build-wpe.sh`.
3. Reconfigure + rebuild WPEWebKit:
   `make wpewebkit-reconfigure -j16 && make wpewebkit -j16` with the host env from the
   WPE guide. Verified CMake result:
   `Found Thunder: .../sysroot/usr/lib/libocdm.so`, `ENABLE_ENCRYPTED_MEDIA:BOOL=ON`,
   `ENABLE_THUNDER:BOOL=ON`; `libWPEWebKit-1.0.so.3.22.5` has `NEEDED libThunder.so.0`
   and 15 undefined `opencdm_*` symbols (resolved by the shim). `CDMProxyThunder` and
   `WebKitThunderDecryptorGStreamer` are compiled into `libWPEWebKit`.
4. Package: `wpe-armhf-runtime-eme.tar.gz`, 68,582,008 B, sha256
   `54c0baeb185386ca064b7b757b906484a8cc92a0d8dde1afcdbc92fa19292662`; max GLIBC 2.36
   across 208 ELFs; `libWPEWebKit-1.0.so.3.22.5` 84,920,360 B sha256
   `ad7439f747e58a5c8d6dead4cf4f522d69026f5b93eeac1f5020c086634c09f9`;
   `libThunder.so.1.0.0` 41,468 B sha256
   `3dc0db0f03f4b2e69657b0cd8c4b36cf95f42354e2fa9f97aed71c79d3a9049a`. Tarball includes
   `usr/lib/libThunder.so*` and `usr/lib/libocdm.so`.

## 3. API surface WPE 2.42 actually uses

Extracted from `CDMThunder.{h,cpp}`, `CDMProxyThunder.{h,cpp}`,
`WebKitThunderDecryptorGStreamer.cpp`, `CDMOpenCDMTypes.h`.

Headers/types (global C names; functions must be `extern "C"` symbols):

- Opaque structs: `OpenCDMSystem`, `OpenCDMSession`.
- Enums:
  - `OpenCDMError`: `ERROR_NONE == 0` (WPE tests `== ERROR_NONE` / `!error`); any nonzero is
    failure. Other names not used by WPE.
  - `LicenseType`: `Temporary`, `PersistentUsageRecord`, `PersistentLicense` (WPE returns these
    unqualified from `thunderLicenseType`; keep them at global scope).
  - `KeyStatus`: `Usable`, `Expired`, `Released`, `OutputRestricted`, `OutputDownscaled`,
    `StatusPending`, `InternalError` (WPE does `using ThunderKeyStatus = KeyStatus;` inside
    `namespace WebCore`, so `KeyStatus` must be a visible global enum/typedef; match WPE's
    switch exactly).
- `OpenCDMSessionCallbacks` struct with exactly these fields WPE assigns:
  ```c
  typedef struct OpenCDMSessionCallbacks {
      void (*process_challenge_callback)(OpenCDMSession*, void* userData,
          const char initDataType[], const uint8_t challenge[], const uint16_t challengeLength);
      void (*key_update_callback)(OpenCDMSession*, void* userData,
          const uint8_t keyIDData[], const uint8_t keyIDLength);
      void (*keys_updated_callback)(const OpenCDMSession*, void* userData);
      void (*error_message_callback)(OpenCDMSession*, void* userData,
          const char message[]);
  } OpenCDMSessionCallbacks;
  ```
  Note WPE's key-update lambda takes `uint8_t keyIDLength`, so keep that exact type to avoid
  function-pointer conversion errors. `process_challenge` length is `uint16_t`.
- Functions:
  ```c
  OpenCDMError opencdm_is_type_supported(const char* keySystem, const char* mimeType);
  OpenCDMSystem* opencdm_create_system(const char* keySystem);
  OpenCDMError opencdm_destruct_system(OpenCDMSystem*);
  bool opencdm_system_supports_server_certificate(OpenCDMSystem*);
  OpenCDMError opencdm_system_set_server_certificate(OpenCDMSystem*,
      uint8_t* serverCertificate, uint32_t serverCertificateLength);

  OpenCDMError opencdm_construct_session(OpenCDMSystem* system,
      const LicenseType licenseType, const char* initDataType,
      const uint8_t* initData, uint32_t initDataLength,
      const uint8_t* cdmData, uint32_t cdmDataLength,
      OpenCDMSessionCallbacks* callbacks, void* userData,
      OpenCDMSession** session);
  OpenCDMSession* opencdm_get_system_session(OpenCDMSystem* system,
      const uint8_t* keyID, uint32_t keyIDLength, uint32_t timeoutMs);
  OpenCDMError opencdm_destruct_session(OpenCDMSession*);
  const char* opencdm_session_id(OpenCDMSession*);
  OpenCDMError opencdm_session_update(OpenCDMSession*,
      const uint8_t* response, uint32_t responseLength);
  OpenCDMError opencdm_session_load(OpenCDMSession*);
  OpenCDMError opencdm_session_close(OpenCDMSession*);
  OpenCDMError opencdm_session_remove(OpenCDMSession*);
  KeyStatus opencdm_session_status(OpenCDMSession*,
      const uint8_t* keyID, uint32_t keyIDLength);
  ```
- `open_cdm_adapter.h`:
  ```c
  #include <gst/gst.h>
  OpenCDMError opencdm_gstreamer_session_decrypt(OpenCDMSession* session,
      GstBuffer* dataBuffer, GstBuffer* subsamplesBuffer, uint32_t numSubsamples,
      GstBuffer* ivBuffer, GstBuffer* keyIDBuffer, uint32_t ivLengthOrFlags);
  ```
  Parameter widths are ABI-internal to our shim/WPE build; match WPE call sites (WPE passes
  `size_t` implicitly converted). Keep callback parameter types exact.

## 4. Mapping OpenCDM -> stock Widevine CDM 16.3/16.4

Reference CDM C++ header: `vendor-oss/vizio-nt72690-fur8.1/.../include/cdm_v16.3/cdm.h`.
For the shim we can either:
- (a) compile C++ with Buildroot GCC 12.3 (`g++`, glibc 2.36, libstdc++ matching TV's
  GLIBCXX_3.4.30) against a small shim copy of the CDM interface, or
- (b) stay pure C and recreate `std::string`/vtables as in `m1-cdm-harness-p6.c`; avoids any
  libstdc++ ABI question but is more tedious for `std::map` in `getKeyStatuses`.

Recommended first implementation: C++ shim with the M1-proven call sequence (C++ ABI stable;
M1 verified SSO std::string layout is the standard GCC new ABI). Reuse M1 harness code for
loading/CDM initialization and keep an M1-style pure-C fallback if ABI trouble appears.

### 4.1 Lifecycle / system object

1. `opencdm_is_type_supported(keySystem, mimeType)`:
   - Return `ERROR_NONE` for `com.widevine.alpha` (and maybe empty contentType) so
     `CDMFactoryThunder::supportedKeySystems()` lists Widevine. Return nonzero for ClearKey /
     PlayReady unless/until shim supports them.
   - WPE's `CDMPrivateThunder::supportsConfiguration` has the check inverted-looking:
     `if (opencdm_is_type_supported(...)) return false;` — i.e. it expects `0` for supported
     codecs/contentType and nonzero otherwise. Return `ERROR_NONE` for valid contentType strings
     of the requested key system; nonzero when unsupported.
2. `opencdm_create_system(keySystem)`:
   - Allocate `OpenCDMSystem` wrapper holding key system, a singleton `widevine::Cdm*`, callbacks
     / session list. Call `WV_Platform_SetUUID()` **before** CDM creation (M1 recipe; default
     `nvtsvppr40` UUID or try known UUIDs from stock `/tkconfig`: nvtsvppr25/30/40 -> version
     0x25/1/6; board 16.4 uses same logic). Load `libwvsrvapi.so` first `RTLD_NOW|GLOBAL`, then
     CDM; `dlsym` mangled `_ZN8widevine3Cdm7versionEv`,
     `_ZN8widevine3Cdm10initializeENS0_16SecureOutputTypeERKNS0_10ClientInfoEPNS0_8IStorageEPNS0_6IClockEPNS0_6ITimerENS0_8LogLevelE`,
     `_ZN8widevine3Cdm6createEPNS0_14IEventListenerEPNS0_8IStorageEb`.
   - `Cdm::initialize(kNoSecureOutput=2, ClientInfo, IStorage, IClock, ITimer, loglevel)` once
     per process (M1 p2/p2b proved `Status=0` with both `kNoSecureOutput=2` and
     `kOpaqueHandle=0`; TV 16.3/16.4 accept both).
   - `Cdm::create(listener, storage, privacy_mode=false)` returns Cdm*. Use per-system (or
     per-origin/session) listener implementing `IEventListener`.
   - IStorage: file-backed directory. M1 proved callbacks fire, but note the M1 p6 pure-C harness
     placed interface destructors at the START of its hand-rolled IStorage/IClock/ITimer/
     IEventListener vtables, while the real ABI puts the destructor pair LAST (verified from the
     in-library `ReadOnlyStorage` vtable: slots 0-5 = read/write/exists/remove/size/list, 6-7 =
     dtors); M1 also returned inverted bool conventions (`read` 1 on ENOENT, `write` 0 on OK).
     Use the real dtor-last layout in the shim. For real EME use a writable directory (candidate
     `/mnt/browser/browser_home/...` or `/mtd_rwarea/widevinecenc/` — stock backend string;
     confirm on TV) and keep origin separation. `createSession` returns **101
     `kNeedsDeviceCertificate` with `sid_len=0`** when `cert.bin` is absent; `initialize` itself
     returns 0. Real device cert provisioning may be needed for licenses; stock device cert may
     be in `/tkconfig/WideVine*.dat` and/or `cert.bin` written by provisioning; check live stock
     Widevine storage contents.
   - IClock: `now()` ms since epoch; ITimer: implement real timers or minimal main-loop/timeout
     scheduling (M1 used stubs; CDM may schedule license expiry/individualization timers).
3. `opencdm_destruct_system`: delete CDM object, free wrapper (keep singleton init state).

### 4.2 Sessions and messages

- `opencdm_construct_session(system, licenseType, initDataType, initData, initDataLength,
  cdmData, cdmDataLength, callbacks, userData, &out)`:
  - Map `LicenseType` to `Cdm::SessionType` (`Temporary`->`kTemporary`,
    `PersistentUsageRecord`->`kPersistentUsageRecord`, `PersistentLicense`->`kPersistentLicense`).
  - `Cdm::createSession(sessionType, &sessionId)` (vtable slot 18; no RVO, per M1 p6).
  - Map `initDataType`: `"cenc"` -> `Cdm::kCenc`; `"keyids"` -> `Cdm::kKeyIds`;
    `"webm"` -> `Cdm::kWebM`; `"cbcs"` -> cenc/`kCenc` with scheme handling (WPE lists
    `cbcs` in supportedInitDataTypes; Widevine likely accepts cenc PSSH for cbcs). Keep
    `initDataType` string copy for callback.
  - `Cdm::generateRequest(sessionId, initDataType, initData)` (slot 19, M1 p6). CDM calls the
    per-CDM `IEventListener::onMessage(sessionId, type, msg)` synchronously during
    create/generateRequest; wrapper's listener forwards via `callbacks->process_challenge_callback`
    (with userData). WPE's `ParsedResponseMessage`: if message starts with `"<digit>:Type:"`
    (7 bytes, `:Type:` suffix) it strips prefix and uses the digit as `MediaKeyMessageType`; if
    no prefix it defaults to LicenseRequest. Simplest is pass raw message with no prefix
    (WPE defaults to LicenseRequest); for individualization/renewal prefix `"<n>:Type:"`.
  - Callback must be asynchronous or safe under WPE's `callOnMainThread` mechanism; WPE
    callback itself calls `callOnMainThread`, so calling synchronously is acceptable if
    WPE's state is ready. Check `m_sessionChangedCallbacks` ordering (appended before
    update/load calls).
  - Set `out` handle; store `sessionId`, callbacks, userData, parent system.
- `opencdm_session_id`: return stored session id C string (stable storage).
- `opencdm_session_update(s, response, len)`: `Cdm::update(sessionId, std::string(response))`.
  CDM listener may emit `onMessage` (license release/renewal) and `onKeyStatusesChange`; WPE
  expects either challenge via `process_challenge_callback` or completion via
  `keys_updated_callback` / key updates. After successful update, call `key_update_callback`
  for each known key id (WPE queries `opencdm_session_status` for each) and then
  `keys_updated_callback` so WPE resolves its `m_sessionChangedCallbacks` (WPE uses success
  without response message => succeeds). On failure call `error_message_callback` / return
  nonzero per OpenCDM semantics.
- `opencdm_session_load`: `Cdm::load(sessionId)` (persistent sessions); notify keys updated.
- `opencdm_session_remove`: `Cdm::remove(sessionId)` (may trigger onMessage release request;
  WPE expects `keys_updated`/session-changed or error callback).
- `opencdm_session_close`: `Cdm::close(sessionId)`.
- `opencdm_destruct_session`: delete wrapper (WPE calls when closing/releasing BoxPtr); do not
  destroy CDM. Note WPE calls close then resets BoxPtr, and destruct later.
- `opencdm_get_system_session(system, keyID, keyIDLen, timeoutMs)`: find a session containing
  `keyID` (search CDM `getKeyStatuses` / stored session maps), waiting up to timeout for key
  update; return non-owning/session handle as WPE wraps in `BoxPtr` (careful: BoxPtr deleter
  calls `opencdm_destruct_session`; original Thunder `get_system_session` returns a session
  handle whose ownership/refcount semantics must be mirrored — see §5).
- `opencdm_session_status(s, keyID, len)`: `Cdm::getKeyStatuses(sessionId, &map)`; look up
  key id raw bytes; map `Cdm::KeyStatus` -> Thunder `KeyStatus` (`kUsable`->`Usable`,
  `kExpired`->`Expired`, `kReleased`->`Released`, `kOutputRestricted`->`OutputRestricted`,
  `kStatusPending`->`StatusPending`, `kInternalError`->`InternalError`; Widevine has no
  OutputDownscaled). If no key, return `StatusPending` (WPE expects that while waiting).
- `opencdm_system_set_server_certificate`: `Cdm::setServiceCertificate(kAllServices, cert)`;
  `supports_server_certificate` -> true if stock CDM supports it (verify; M1 can test).

### 4.3 GStreamer decrypt adapter

`opencdm_gstreamer_session_decrypt(session, dataBuffer, subsamplesBuffer, numSubsamples,
ivBuffer, keyIDBuffer, last)` is called from the GStreamer decryptor on streaming threads (see
`WebKitThunderDecryptorGStreamer` -> `CDMProxyThunder::decrypt`).

Implementation outline:
1. Map `GstBuffer`s with `gst_buffer_map(..., GST_MAP_READWRITE)` (data must be decrypted in
   place); map iv/keyid buffers read-only. Subsample buffer layout is GStreamer's CENC
   protection-meta convention: `numSubsamples` entries packed back-to-back, each 6 bytes =
   big-endian `uint16 clear_bytes` + big-endian `uint32 protected_bytes` (qtdemux packs
   `n_subsamples * 6` bytes into the `subsamples` GstBuffer; confirmed in
   `qtdemux.c:2953-2979`). Convert each entry to `widevine::Cdm::Subsample{clear_bytes,
   protected_bytes}`.
2. Build `widevine::Cdm::DecryptionBatch`:
   - `samples = &sample` (samples_length=1), `Sample.input.iv/iv_length` (expand 8-byte CENC
     8-byte IV to 16 bytes per CENC spec if needed; WPE passes GstBuffer with IV bytes; Widevine
     requires 16-byte IV), `data/data_length`, `subsamples/subsamples_length`.
   - `OutputBuffer.data` = same mapped data pointer, `data_length` = input length.
   - `key_id/key_id_length` from keyIDBuffer.
   - `encryption_scheme` = kAesCtr for cenc (or cbc for cbcs if shim knows session scheme),
     `is_secure=false`, default pattern.
3. Call `Cdm::decrypt(sessionId, batch)` (or `Cdm::decrypt(batch)` global overload using keyID)
   and return `ERROR_NONE` on `kSuccess`; map other statuses to nonzero `OpenCDMError`.
   M1 has not yet exercised decrypt() with real keys; this is the first new CDM API call to
   validate on TV after provisioning.
4. GStreamer dependency: `open_cdm_adapter.h` can include `<gst/gst.h>`; link shim to
   gstreamer-1.0 (already in WPE runtime).

## 5. Semantics/ABI pitfalls to verify

- `opencdm_get_system_session` returns an `OpenCDMSession*` wrapped by WPE in `BoxPtr` with
  deleter `opencdm_destruct_session`. If the shim returns an alias to an existing session that
  WPE already owns, double destruct unless refcounted or destructor is idempotent/no-op for
  borrowed handles. Design wrapper with refcount or make `destruct_session` safe for handles
  also held by `CDMInstanceSessionThunder`.
- WPE `CDMInstanceSessionThunder::requestLicense` sets `m_session` and holds `BoxPtr`; proxy
  `CDMProxyThunder` may cache the same session; original Thunder likely allocates/reference
  counts. Add atomic refcount in shim wrapper and have all getters return same object.
- `onKeyStatusesChange` can fire on CDM threads; WPE callbacks use `callOnMainThread`, but
  `opencdm_gstreamer_session_decrypt` runs on GStreamer streaming thread. Protect session map /
  key status with mutex; avoid calling CDM concurrently without serialization or rely on
  Widevine thread-safety (verify).
- CDM 16.4 board lib vs 16.3 header: M1 validated both initialize/createSession slots;
  decoded vtables confirm **slot 18 = createSession, slot 19 = generateRequest** in both 16.3
  (0x1e55ec, 0xa4329 / 0xa44fd) and 16.4 (0x2258e4, 0xa1111 / 0xa1301); slot 0 is inherited
  ITimerClient::onTimerExpired, slots 1-2 destructor pair, Cdm methods start at slot 3. Validate
  every new vtable slot (decrypt, update, close, load, remove, getKeyStatuses, setServiceCertificate)
  against 16.4 by vtable slot disassembly or M1-style probe before relying on it. Keep option to
  use 16.3 NVT copy if 16.4 ABI differs (TPV/board copy is picked by LD_LIBRARY_PATH).
- Provisioning: M1 `createSession` returned 101 `kNeedsDeviceCertificate` (sid_len=0) with empty
  IStorage; no M1 run reached status=0/sid_len=22 or generateRequest. Need inspect stock
  TV Widevine store (`/mtd_rwarea/widevinecenc/` string in `libuvadrmbackend-widevine.so`,
  likely origin storage) and either seed cert/usgtable from TV or implement provisioning flow
  (getProvisioningRequest -> POST Google provisioning -> handleProvisioningResponse) in the
  shim. Without cert, real license servers may reject or CDM may fail.
- Key systems: WPE's factory checks Widevine, ClearKey, PlayReady. Start with Widevine only
  (`com.widevine.alpha`); ClearKey could be handled with a tiny AES-CTR/fake CDM or stock
  ClearKey path; PlayReady needs stock libplayready-4.0 (separate adapter, not in scope).
- `opencdm_gstreamer_session_decrypt` signature last parameter unknown; our header defines it,
  only internal ABI matters. Verify subsample buffer layout from WPE source before coding.

## 6. Suggested probe sequence before full EME

1. Build a tiny C++ `libThunder.so` shim + headers and test `opencdm_*` functions standalone
   on TV with an M1 PSSH (keyids/cenc), file storage, and a fake license response -> check
   callbacks fire (`process_challenge`, `keys_updated`, `session_status`).
2. Test `Cdm::update` with a real license (e.g., a public Widevine test license / temporary
   server) and then `Cdm::decrypt` with a small CENC sample; validate output bytes on TV.
3. Build WPE with `ENABLE_ENCRYPTED_MEDIA=ON -DENABLE_THUNDER=ON`; verify
   `navigator.requestMediaKeySystemAccess("com.widevine.alpha", ...)` resolves in the WPE view.
4. Test an EME test page with ClearKey/Widevine; then video playback via MSE + decryptor.
5. Rebuild media runtime tarball with `libThunder.so`; update §23.4/report.

## 7. Immediate next actions (when M4 starts)

- [x] Write `open_cdm.h` + `open_cdm_adapter.h` matching §3 and confirm WPE compiles with them
  (`ENABLE_ENCRYPTED_MEDIA=ON ENABLE_THUNDER=ON`) — third WPE build verified.
- [x] Implement `libThunder.so` skeleton -> Widevine CDM via M1 recipe; standalone test
  (peer PR #33 shim; update/close wired, getKeyStatuses/decrypt TODO).
- [ ] Inspect TV stock Widevine storage/provisioning files (`/mtd_rwarea/widevinecenc/`,
  `/mnt/browser/...`) and Widevine CDM 16.4 vtable slots for all methods used.
- [x] Rebuild WPE third pass and package `wpe-armhf-runtime-eme.tar.gz`.

## 8. HTTPS/TLS and CDMThunder follow-ups (verified 2026-12-21)

- **HTTPS was missing** in the third-pass runtime: the Buildroot config lacked
  `BR2_PACKAGE_LIBSOUP_SSL`, so there was no glib-networking and libsoup had no TLS
  backend (no `usr/lib/gio/modules`). Both defconfigs now set
  `BR2_PACKAGE_LIBSOUP_SSL=y` (glib-networking 2.70.1, GnuTLS 3.8.3, nettle 3.8.1,
  libunistring 1.1, p11-kit 0.24.1). `make glib-networking` finished exit 0 in ~1 min.
- GnuTLS default trust store patched to the firmware's read-only Mozilla CA bundle:
  `--with-default-trust-store-file=/mtd_apexe/board/bin/cacert.pem`
  (`patches/buildroot/0003-package-gnutls-trust-firmware-ca-bundle.patch`), since the
  runtime carries no p11-kit trust module or ca-certificates.
- Packaging trap: `/mtd_apexe/board/lib/libgnutls.so.30` precedes the runtime on the TV
  library path. `package-runtime.sh` sets RPATH `$ORIGIN/../..` on
  `usr/lib/gio/modules/libgiognutls.so` with `patchelf --force-rpath` so it loads the
  runtime's GnuTLS. On-TV verified: EME smoke page fetched licence and media directly
  over HTTPS and played; expired/wrong-host/self-signed hosts refused with
  `Unacceptable TLS certificate`.
- CDMThunder `load()` fix (Patch A, upstream-equivalent, in recipe
  `patches/wpewebkit/0004-CDMThunder-check-the-load-failure-message-for-null.patch`):
  `sessionFailure` passes a null message; `loadSession` failure branch called
  `isEmpty()` on it, killing the WebProcess on
  `createSession('persistent-license').load('x')`. After fix: rejects with
  `NotSupportedError`, page stays alive.
- Fourth-pass runtime: `wpe-build/wpe-armhf-runtime-eme-tls.tar.gz`, 74,720,978 B,
  sha256 `90f4073e0cdd9de02ff7c6b312b33ae0509b48fe679eca6cebd4a308366e4455`; 226 ELFs,
  max GLIBC 2.36. `libWPEWebKit-1.0.so.3.22.5` 84,920,456 B, sha256
  `44183828c865151f64541c6ff847544afd012395338bda83d6303a7883654429` (includes the
  CDMThunder `load()` fix). Encrypted playback over direct HTTPS passes.
