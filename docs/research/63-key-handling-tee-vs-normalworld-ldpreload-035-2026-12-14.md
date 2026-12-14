# 63 — Key handling: TEE-backed DRM vs normal-world device identity (live LD_PRELOAD trace, V056.010.035.001)

Date: 2026-12-14
Status: **REPORTED** (external hardware, `50PUS7810/12` on `V056.010.035.001`;
runtime `LD_PRELOAD` trace; not maintainer-reproduced).
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS,
kernel `6.1.124-gd063554eebf5-ab6`, running **V056.010.035.001**. All findings
are from the author's own unit under authorized research. No key material,
certificates, or device identifiers are reproduced here (ADR 0001/0004/0007).

## 1. Question and verdict

Doc 62 §5 showed the `devcfg` keystore is readable but **wrapped at rest**, and
asked whether a software "memory dumper" could recover the keys in plaintext.
This note answers it, statically and then by a live runtime trace.

**Verdict — the box has two key tiers:**

| Tier | Keys | Where unwrapped | Recoverable from software (with root)? |
| :--- | :--- | :--- | :--- |
| **DRM content protection** | Widevine, PlayReady, FairPlay (`zgpriv*`, `WideVine*`, `bgroupcert*`) | **Secure world** (OP-TEE Trusted App, via `TEEC_InvokeCommand`) | **No** — plaintext never enters normal-world memory; blocked by the TrustZone boundary, not by kernel privilege |
| **Device identity / provisioning** | the `PSTVK*` bundles (device certificate + its private key, CA cert) | **Normal world** (OpenSSL AES-128-CBC in `libmgr_cust.so`) | **Yes** — the wrapping key is itself used in normal-world memory and was captured live |

The practical consequence: an attacker who already has root (a capability this
repo documents elsewhere) can recover the **device identity private key**, but
**cannot** recover the DRM device keys. Content protection stays intact; device
identity does not. An old kernel does not change this — the DRM barrier is the
hardware secure/normal-world split, which kernel-level code execution in the
normal world does not cross.

## 2. Static split (why the two tiers exist)

From the shipped libraries (`readelf` of each; the 035 DRM libs are
byte-identical to the 026 copies analyzed, per doc 59):

- **`libes2tee.so`** imports the full OP-TEE client API (`TEEC_OpenSession`,
  `TEEC_InvokeCommand`, `TEEC_AllocateSharedMemory`, …), needs `libnteec.so`,
  and does **no in-process crypto**. The DRM key files (`WideVine*`, `zgpriv*`,
  `bgroupcert*`) are referenced by `libdrmkeyaccess.so` + `libes2tee.so` +
  `libplayready-*.so` — i.e. marshalled into the TEE.
- **`libmgr_cust.so`** imports OpenSSL `EVP_aes_128_cbc` / `EVP_Decrypt*`
  (needs `libcrypto.so.3`), has **no TEE symbols**, and is the library that
  references `PSTVK*`, `tpvaes_TITAN.key` and `nflx.idfile`. Its decrypt path
  is PLT thunks at `0x48350` (`EVP_aes_128_cbc`), `0x4a018`
  (`EVP_DecryptUpdate`), `0x4abc4` (`EVP_DecryptInit_ex`) — all normal-world.

So DRM keys are designed to be used only inside the TEE, while device-identity
material is decrypted in ordinary userspace (because normal-world services need
the device certificate, e.g. to authenticate to the vendor backend).

## 3. Live method — LD_PRELOAD trace of `framework-daemon`

`framework-daemon` (domain `appmgr_t`) is the only normal-world consumer of
`libmgr_cust`. It was traced with a small, fail-safe `LD_PRELOAD` interposer
([`tools/evp_hook.c`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/evp_hook.c)) that logs `EVP_DecryptInit_ex`
key/IV, `EVP_DecryptUpdate` I/O, and `TEEC_InvokeCommand` command ids. Notes:

- **Injection** used the stock `/swdl/framework-daemon` override slot
  (`run_custom_impl.sh:137` bind-mounts it over the real binary if executable).
  A wrapper there set `LD_PRELOAD` and `exec`'d a copy of the real daemon. Fully
  reversible (`rm` the wrapper); no flash writes.
- **`framework-daemon` is a PIE** that derives its resource base from
  `readlink("/proc/self/exe")` (`main`, string at `0x82784`). Running it from a
  copy would break that, so the hook spoofs the `/proc/self/exe` readlink back
  to the canonical path. With the spoof the daemon booted healthy.
- **Recovery** was independent: dropbear SSH + telnet come up *before*
  `framework-daemon`, so a broken daemon could never lock the box out. (It did
  not break.)
- Validated before use: the `.so` loads cleanly into a dynamic process and the
  readlink spoof returns the canonical path (smoke-tested on `/bin/sh`).
- The build target glibc (zig `arm-linux-gnueabihf`, ≤ `GLIBC_2.34`) is
  forward-compatible with the TV's `glibc 2.36`. `_FORTIFY_SOURCE` had to be
  disabled or the `readlink` interposer does not export.

## 4. Live results (one cold boot)

- **`TEEC_InvokeCommand`: 58 calls** into the TEE, from `framework-daemon`, the
  `omi_worker`s, and `load_ta_sec` (the Trusted-App loader):

  | cmd id | count |
  | :--- | :--- |
  | `0x34` | 24 |
  | `0x32` | 22 |
  | `0x01` | 8 |
  | `0x39` | 2 |
  | `0x16` | 2 |

  The repeated `0x34`/`0x32` pairs are the per-operation secure crypto; this is
  the DRM/secure-storage path, and its plaintext stays in secure memory.

- **`EVP_DecryptInit_ex`: 2 calls**, one unique AES-128-CBC key+IV, captured in
  plaintext from normal-world memory (redacted).

## 5. What the normal-world key decrypts

Correlating the captured key against the on-disk `devcfg` blobs (offline
AES-128-CBC), it decrypts the **`PSTVK*` provisioning bundles** to JSON:

- `PSTVK020` → `{ VERSION, PRODUCT_ID, PRODUCT_TYPE, PRODUCT_GROUP, KEYPAIR,
  DEVICECERTIFICATE, CACERTIFICATE }`
- `PSTVK035` → `{ certificate.pem, certificate_chain.pem, privateKey.pem }`

i.e. the device's **identity certificate and its private key** (ECDSA P-256,
TPV-issued under a TrustAsia-anchored chain, `Digital Signature` key usage), plus
the CA chain. Its consumers are `libmgr_cust` (via `APP_MGR_IMMatterP_*` —
certificate status, pairing, QR code), `iotapp` and `chip-tv-app`, so this is a
**device attestation identity used in the Matter / IoT-commissioning path**
(alongside the `amazon_iot` and `cast_cert` blobs in the same keystore). It is
protected **only** by the normal-world AES key, so with root it is fully
recoverable. (Only JSON field names are listed here; no key, certificate, or
identifier bytes are reproduced — ADR 0004/0007.)

**Correction — this is *not* the `TitanOS-Signature` key.** An offline test
settled it: the captured `TitanOS-Signature` over a `POST /v1/authenticate` body
is a **32-byte HMAC-SHA256** (hex) keyed by a separate *symmetric* "DM key"
(handled by statically-compiled code in `libnettvp`; `dp_check_dm_key` is a stub,
`dpc_dev_extractDMKeyFromCSV` pulls a field from a loaded CSV). It is **not** an
ECDSA signature, so the P-256 identity key above does not produce it. HMAC-SHA256
over the captured body with 69 candidate keys (the captured AES key, every
`devcfg` blob, the decrypted `PSTVK` fields, serial/MACs) produced **no match**,
so the DM key is a distinct device secret this work did not locate. The vendor
backend's device auth and the Matter/IoT device identity are two separate keys.

## 6. Threat model and cleanup

- **Device identity** (cert + private key): recoverable by any code already
  running as root on this platform. Mitigation would require moving its unwrap
  into the TEE as the DRM keys already are.
- **DRM content keys**: not recoverable from the normal world; the TEE boundary
  holds even against kernel-level normal-world code. No DRM circumvention is
  implied or provided here.
- The instrumentation was removed after the trace (wrapper + copy deleted, the
  on-device trace log — which held the captured key — deleted). The daemon
  binary is byte-identical to stock; next boot runs stock.

Evidence:
[`ld-preload-keytrace-summary.txt`](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/tpn256e-50pus7810-v010026/ld-preload-keytrace-summary.txt)
— redacted method + `TEEC` histogram + the architectural conclusion (no keys).
Tool: [`tools/evp_hook.c`](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/evp_hook.c).
