# 58 — Custom-firmware feasibility on TPN256E, V056.010.026.001

Date: 2026-12-12
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC,
Titan OS, kernel `6.1.124-gd063554eebf5-ab6`.
Depends on: doc 57 (firmware-integrity chain). This doc is the feasibility
conclusion that falls out of 57's findings.

## 1. Verdict

"Can we run our own firmware?" splits in two, and doc 57 pins the exact
boundary between the halves:

- **Custom userspace firmware — YES, and it already works.** Everything
  from the kernel's loadable-module layer up is ours, persistently across
  cold boots, without defeating any signature.
- **A self-signed boot image (own bootloader/kernel flashed to the secure
  partitions, booting on a stock unit) — NO.** The SoC root of trust
  (OTP-fused key, encrypted `xboot`/`secos`/`kernel`) is a hardware wall we
  cannot cross in software.

The line between them is the boundary between the *encrypted/OTP-rooted*
boot chain (closed) and *everything the running Linux system can be made to
do* (open, because mainline integrity enforcement is absent — doc 57 §4–§5).

## 2. What is already achievable (custom userspace)

All demonstrated on this chassis this session or in docs 54–56:

- **Persistent root** via `/mtd_rwarea/apdat/root_boot.sh` (doc 54).
- **Replacement launcher** (Cactarium) + Dropbear SSH + custom boot
  services, surviving cold boot (doc 55).
- **Arbitrary ring-0 code via unsigned kernel modules.** `CONFIG_MODULE_SIG_FORCE`
  is off and `.builtin_trusted_keys` is empty (doc 57 §5); we loaded our own
  `mii`/`usbnet`/`r8152` built from the matching GKI source (doc 56 + kernel
  build). The kernel accepts any module whose vermagic matches
  `6.1.124-gd063554eebf5-ab6` — no signature required.
- **Overlay any stock content** by bind-mounting a writable file over the
  RO mountpoint. `/mtd_rwarea` (`apdat`), `/mtd_tmpdat` (`tmpdat`) and
  `/swdl` (`sw_dl`) are plain RW ext4 (doc 57 §3 / `fw-integrity-runtime-A`).
  The launcher already does this for `PHI/page`; `run_custom_impl.sh`
  itself bind-mounts `framework-daemon` from `/swdl/` when present
  (doc 57 §7.4). **This sidesteps NFSB entirely** — you never write the
  signed partition, you shadow its mountpoint from a writable one.

Net: we control the device from the kernel module layer up, persistently,
today. For the usual homebrew goals — launcher, services, networking,
kernel features via modules, performance tuning — this *is* "our own
firmware."

## 3. What is blocked (a signed/encrypted boot image)

Doc 57 §2–§3 established the lower chain is encrypted at rest and rooted in
OTP fuses:

- `xboot`, `uboot`, `secos`, `kernel` ship as uImage wrappers whose payload
  bodies have Shannon entropy ≈ 8.000 and no recoverable strings — i.e.
  ciphertext, not compression (doc 57 §2.1).
- The decrypt/verify key is **OTP-fused into the NT72690 die and never
  leaves it**. We hold only the firmware-signing *public* key (verify, not
  sign — doc 57 §7.3), and no private key material exists anywhere on the
  box.

Consequences:

- We cannot produce a validly encrypted+signed `xboot`/`secos`/`kernel`.
- The OTA path won't help: `libfwup` verifies **RSA-2048/PSS/SHA-256** over
  every `TIMGPKGVER40` package before flashing (doc 57 §7.2). We can verify
  a package with the public key; we cannot forge one.
- A direct eMMC rewrite (Novatek ROM download mode / JTAG) can put arbitrary
  bytes on flash, but the BootROM rejects an unsigned/mis-encrypted `xboot`
  at power-on, so it does not get us a booting custom image.
- The userspace `nvtfw_enable_secure_boot` interpose/bypass (doc 57 §7.2,
  §8.3) is circular: it only matters once you already have root, and it
  still cannot make the BootROM accept a modified kernel.

## 4. The middle ground: custom kernel

Two different things get conflated under "custom kernel":

- **Flash a custom kernel image** to `ker0`/`ker1` (`mmcblk0p17/18`):
  **blocked** — the kernel partition is encrypted and (per `SWType:secure`)
  verified by the secure boot chain. Needs the OTP key.
- **Inject custom kernel code** at runtime via unsigned modules: **works**
  (§2). So kernel-level customization — new drivers, hooks, behavior — is
  achievable without replacing the on-flash kernel. A fully custom kernel
  *image* is not.

For most purposes the module path is sufficient. The gap is only: changes
that must exist before `init` (early boot, a different base kernel config
that a module can't retrofit, or removing a built-in the vendor compiled in).

## 5. The NFSB open question is off the critical path

Doc 57 §6/§8.2 leaves open whether the Novatek **NFSB** dm-target enforces
its per-block sha256 at read time (dm-verity-style) or only validates the
signed root hash at setup and then runs as a linear remap. Read-only dm
geometry (doc 57 §6.4 "Geometry update" / `fw-integrity-runtime-H.txt`)
**leans toward the latter**: `dm-0` maps exactly `raw − 4 KiB` (it shaves
precisely the NFSB header and exposes the body linearly), the tail past the
squashfs is far too large to be an in-use hash tree, and the dm sysfs
name/uuid nodes return EIO (a custom `nfsb` target, not stock `dm-verity`).
Still a lean, not proof.

It does **not** gate custom firmware either way, because the bind-mount
overlay in §2 never writes the NFSB-backed partition — it shadows the
mountpoint from a writable ext4. NFSB would only matter if you specifically
wanted to modify the RO rootfs *at rest* (block-level) instead of overlaying
it. We have no need to.

Closing the question is therefore optional. The only definitive runtime test
is intrusive (a block-level write to the live `/mtd_apexe` eMMC partition,
`mmcblk0p32`), which risks the running system and is **not** the "safe
passive test" an earlier draft of doc 57 §8.2 called it — see §6 below. A
non-destructive alternative is a small custom kernel module that reports the
dm target type for `dm-0`/`dm-1` (`linear` vs a Novatek `nfsb` target);
that reads kernel state instead of writing flash, at the cost of writing and
loading the probe module.

## 6. Correction to doc 57 §8.2

Doc 57 §8.2 described the NFSB enforcement test as a "safe passive test."
That is wrong and is corrected here:

- To observe enforcement you must write a byte **inside the dm-mapped
  range** and read it back through `/dev/mapper`. Writing *past* the mapped
  range (the genuinely harmless case) is unobservable through the mapper and
  proves nothing.
- A write inside the mapped range lands in live `/mtd_apexe` content (apps,
  libraries including `libfwup.so.4.0`, and `framework-daemon` itself). If
  NFSB enforces, that block returns I/O errors on every later read; if it
  does not, you have flipped a byte in a live system file. Either way the
  running TV can malfunction until a full re-flash.
- Re-flash recovery is possible (the owner has downgrade-flashed this
  chassis before — `UPDATE_MECHANISM_ANALYSIS.md` §11), but it interrupts
  the device and is not "passive."

Treat the NFSB write test as a deliberate, consented, recoverable-by-reflash
experiment, not a casual probe.

## 7. What would unlock full custom firmware

Only three routes, all out of practical/ethical reach here:

1. **The SoC OTP-fused private key** — a hardware secret that never leaves
   the die; not extractable in software.
2. **A BootROM / `xboot` vulnerability or hardware fault-injection
   (glitching) attack** on NT72690 secure boot. This is a serious
   hardware-RE effort, and the encrypted blobs cannot even be studied
   statically without the key first. Out of scope for this software-only
   research.
3. **A leaked or vendor-obtained TPV signing key** — not something to
   pursue.

## 8. Practical recommendation

Build on the open half. For a "custom firmware" experience:

- Keep the stock, signed bootloader + kernel.
- Ship customizations as (a) unsigned kernel modules for ring-0 features and
  (b) a writable overlay tree (under `apdat`/`tmpdat`/`sw_dl`) bind-mounted
  over the stock mountpoints at boot from `root_boot.sh` — exactly the
  pattern docs 54–55 already use.
- This gives a persistent, reproducible, fully-custom userspace + kernel-
  module stack with zero need to defeat NFSB, the OTA signature, or the OTP
  root of trust.

A cold-boot-signed custom *image* that boots on a stock unit is the one
thing doc 57's findings confirm is not reachable in software. Everything a
homebrew firmware is actually wanted for is reachable without it.
