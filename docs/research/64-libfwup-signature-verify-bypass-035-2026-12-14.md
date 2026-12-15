# 64 — Firmware updater (`libfwup`) signature-verify: where it's sound, and the root-only bypass

Date: 2026-12-14
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS,
firmware V056.010.035.001. Author's own unit, authorised research. No keys are
reproduced (ADR 0001/0004/0007).

> **Status — static analysis only; NOT tested on hardware.** Unlike the
> live-verified notes (62/63), everything below is read from decompilation. The
> weak-symbol override and the MD5-only acceptance are inferred from the control
> flow of `nvtfw_verify_whole_image`; they were **not** demonstrated by building
> and flashing a crafted image, and the downstream claims (what a bypassed
> updater would and would not boot) are reasoned, not observed. Treat the
> severity as analytical until a controlled test confirms it.

## 1. Verdict

The userspace updater `libfwup.so.4.0` verifies the whole `.upg` with
**RSA-2048/PSS/SHA-256 before it parses or acts on any content** — good hygiene,
no pre-auth parsing bug in the main path. But the check is **gated by a weak
symbol with an MD5-only fallback**, so code already running **as root** can
disable it at runtime (`LD_PRELOAD` / drop-in `.so`) and make the updater accept
any image that carries a correct **MD5**. This is a *local* bypass on an
already-rooted TV, **not** a signing capability: the RSA **private** key is not
on the device (it only ships the public key), and the pre-Linux **BootROM/OTP**
chain still re-verifies the boot stages at boot, so a custom *kernel/boot* image
still will not boot. The reachable surface is the rootfs / `ap` / components —
the BootROM-unprotected partitions.

## 2. The verify flow (why it's sound by default)

`nvtfw_verify_whole_image(FILE*)` (035 `0x16e7c`), decompiled:

```c
if (nvtfw_enable_secure_boot() && nvtfw_sec_verify_whole_img_sign(file)) {
    // RSA-PSS signature FAILED -> "fatal: fake or broken update image", abort
}
// else: read 0x120 header; require magic "TIMG"/"PKGV"/"ER40";
//       stream MD5 over the whole file; compare to header MD5; ok/fail.
```

- The **RSA-2048/PSS/SHA-256** check (`nvtfw_sec_verify_whole_img_sign`, doc 57
  §7.2) runs **first**, over `header(0x120) ++ payload`, before the header is
  parsed or the payload is touched. A tampered image is rejected before any
  content-dependent work — no pre-auth memory-corruption path here.
- The signing key is the **public** key embedded in `libmgr_cust`
  (`-----BEGIN PUBLIC KEY-----`, doc 57 §7.3). `libfwup` only *verifies*; it holds
  no private key (the `mbedtls_pk_sign` present in the binary is just the full
  static mbedTLS, unused for a device-held private key). Confirmed: no RSA/EC
  private key is embedded in `libfwup`/`libmgr_cust` (the `BEGIN … PRIVATE KEY`
  strings there are mbedTLS PEM-type parser literals).

## 3. The bypass (requires pre-existing root)

Two soft spots combine:

1. **Weak gate.** `nvtfw_enable_secure_boot()` is a hardcoded `return 1` **but a
   weak symbol**. It is *not* flippable by any file/config/env — but a strong
   definition that returns 0, provided ahead of `libfwup` in the link order,
   wins.
2. **`&&` short-circuit + MD5 fallback.** If the gate returns 0, the
   `&& nvtfw_sec_verify_whole_img_sign(...)` is never evaluated — the RSA check
   is skipped entirely — and control falls through to the **MD5** comparison.
   MD5 is an integrity check, not a signature; an attacker who builds the image
   sets its header MD5 to match. So "gate = 0" ⇒ **any MD5-consistent image is
   accepted.**

Three equivalent ways to flip it, all needing root (which this platform already
grants — doc 54/59):

- **`LD_PRELOAD`** a `.so` that exports `nvtfw_enable_secure_boot` returning 0,
  into the updater process (`framework-daemon`), using the exact technique and
  harness proven in doc 63 (`tools/evp_hook.c`: stock `/swdl/framework-daemon`
  bind-mount slot + `/proc/self/exe` spoof, fully reversible).
- Equivalently, interpose `mbedtls_pk_verify` (or `nvtfw_sec_verify_whole_img_sign`)
  to force a success return.
- Or bind-mount a patched `libfwup`/shim over the RO board lib via the same
  `/swdl` override mechanism.

No turnkey signature-defeat payload is included here; the mechanism is documented
because it follows directly from the already-published weak-symbol observation
(doc 57 §7.2) and the already-published injection harness (doc 63).

## 4. What it does and does not get you

| | |
| :--- | :--- |
| **Does** | Make *this* rooted TV's updater accept a locally-built image that only needs a correct MD5 — i.e. write custom content to the partitions `libfwup` flashes. |
| **Does not** | Yield any private key. There is no RSA private key on the device; you cannot sign an image that an *unmodified* TV would accept. That needs TPV's offline signing key. |
| **Downstream limit** | The **BootROM/xboot/secos** chain re-verifies the boot stages against the **OTP-fused** root of trust at boot (doc 57 §2, doc 58). A custom **kernel/boot** image is still rejected there — it will not boot. |
| **Reachable surface** | rootfs / `ap` / `apext` partitions, where NFSB is the only gate and its per-block enforcement is unproven (doc 57 §6.4). |

So this is consistent with doc 58's conclusion — **custom userspace yes, custom
boot image no** — and simply shows the *userspace* signature enforcement is a
root-defeatable weak-symbol gate rather than a hard barrier.

## 5. Hardening notes (for the vendor)

- Make `nvtfw_enable_secure_boot` a strong symbol (or inline the policy) so it
  cannot be preempted; remove the MD5-only fallback — a failed/absent RSA check
  should be fatal, never "fall back to a checksum."
- These are moot against an attacker who already has root; their value is
  defence-in-depth and raising the bar for a userspace-only compromise.

Cross-refs: doc 57 (integrity chain, RSA/PSS verify, weak symbol), doc 58
(custom-firmware feasibility), doc 63 (the `LD_PRELOAD` harness this reuses).
