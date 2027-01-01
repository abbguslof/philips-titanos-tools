# 75 — Universal track: own code on any rooted Titan OS TV

Date: 2027-01-01
Status: **PLAN**. No new hardware test. This note sets the order of work and
the gates. It also records which claims from a review of the deep jailbreak
roadmap hold up.

## 1. Goal and limits

An owner with a USB stick should be able to run their own userspace and their
own kernel modules on their own TV, and keep them across a cold boot. The
track needs no eMMC programmer, no opened chassis, and no write to a boot
area, `p9`, or an NFSB partition.

The ceiling is Level 3.5 of the [roadmap ladder](25-deep-jailbreak-roadmap.md#the-ladder)
on field units: persistent root, custom userspace, a module carrier, and
runtime kernel primitives. Level 3.5 fits because it lives in RAM: a cold boot
returns the stock kernel. Level
4 (a modified boot stage or a bootable modified NFSB) stays on the lab bench
track in doc 25 Phases R and D. It needs a proven restore, and today that
means a programmer.

[Doc 58 §8](58-custom-firmware-feasibility-v010026-2026-12-12.md#8-practical-recommendation)
already shows the target is reachable without Level 4: keep the signed boot
chain and kernel, load unsigned modules for ring-0 features, and bind-mount a
writable overlay over the stock mount points from `root_boot.sh`.

## 2. Claims reviewed

| Claim | What the repo shows | Status |
| :--- | :--- | :--- |
| A register bit in ATF skips the signature check in factory mode. | No register, bit, or ATF symbol in any note. Doc 25 route 3 is a generic "verifier bypass that survives the boot chain." The ATF and XBoot images are encrypted ([doc 46](46-level4-boot-chain-map-2026-11-22.md)). | Not supported |
| An internal CAN bus accepts a factory write to a boot partition. | No CAN bus in the service manuals ([71](71-spn256e-service-manual-2026-12-22.md), [72](72-tpn256e-service-manual-2026-12-22.md), [73](73-tpn236e-service-manuals-2026-12-23.md)) or any note. | Not supported |
| RPC injection reaches the kernel exception handler. | [Doc 42](42-tpn236e-43pus7608-rpc-injection-root-2026-11-21.md) injects a shell command as `idtv`, and root follows from `customer_env.sh` on reboot. It gives no control of the boot flow. | Not supported |
| NFSB per-block enforcement is open ([57 §9](57-firmware-integrity-chain-v010026-2026-12-12.md#9-open-questions), [58 §5](58-custom-firmware-feasibility-v010026-2026-12-12.md#5-the-nfsb-open-question-is-off-the-critical-path)). | On the lab, the stock mapping is `linear` plus `verity`, and a modified block returns EIO against the stock tree ([43](43-nfsb-dm-mapping-2026-11-22.md), [44](44-nfsb-verity-data-path-2026-11-22.md)). | **VERIFIED** on the lab; field units unmeasured |
| A modified NFSB can be tested in the unused slot. | Slot 0 fails `lnikauth` ([doc 48](48-ab-switch-failure-2026-11-22.md)). A bootable-NFSB test has to write the active slot. | Bench track only |
| A runtime verifier patch makes a modified rootfs bootable. | The persistence hooks run from `run.sh` after the signed kernel has checked the NFSB headers. A patch from the hook arrives too late for that boot. | Not a path; use the overlay |

## 3. Entry points by model

The track starts from root. Root depends on the firmware.

| Entry | Models | Notes |
| :--- | :--- | :--- |
| USB autoroot | `55PUS8000/12`, `55PUS8450/12`, `55PUS8500/62`, `50PUS7810/12`, `77OLED760/12`, `55PUS9050/12`, `55PQS8501/12` | [USB autoroot guide](../guides/usb-autoroot.md) |
| USB flag, CDP and RPC bridge | `43PUS7608/12` | Physical; [doc 42](42-tpn236e-43pus7608-rpc-injection-root-2026-11-21.md) |
| No working entry | `50PUS8909/12` (autoroot failed), `70PUS8108/60` (no root) | Field reports welcome |
| Fixed UID 0 command, interactive root open | `55PUS8108/12` | [Doc 41](41-tpn236e-55pus8108-2026-11-21.md) |

## 4. Steps

Each step has a gate. Do not start a step until the one before it passes on
the same firmware. Each step passes on the lab TV first. Only then does it
go into a release, and the release notes say which firmware it was tested
on. Field reports that arrive fill other rows of the matrix.

### U0: readiness report (T1, read-only)

Run `tools/deep_probe.py` and keep its **Readiness summary** table with the
run notes. The table carries the firmware string, kernel, persistence hook,
`modules_disabled`, the `ndp_logo.ko` vermagic, CFI and module-signing config
when `/proc/config.gz` exists, SELinux mode and policy hash, the `libfwup`
hash, the persistence markers, and free space.

Gate: the report exists for the firmware and the redaction review passed.

### U1: carrier portability (T2, owner-run)

Build the carrier from the TV's own `ndp_logo.ko` with
`tools/build_carrier.py` and follow the rollback in
[doc 37](37-kernel-carrier-level-3-5.md). Only a TV's owner loads a module on
it, and only from a release that passed this gate on the lab.

- Gate: the module loads, the parameter reads and writes, `rmmod` works, and a
  cold boot returns the stock state.
- Stop: an oops or a hang. Record it and do not retry on that firmware until
  the cause is known.
- Tooling gap: `build_carrier.py` always requires a KCFI hash match. The
  `TPN236E` units run kernel `4.19.261` ([doc 41](41-tpn236e-55pus8108-2026-11-21.md)),
  which needs a non-KCFI build mode. **OPEN**.

### U1b: Level 3.5 primitives (T2)

Port the lab primitives in this order, one build at a time. Each one resolves
its target through `/proc/kallsyms`, so no offset is hardcoded.

1. Reads only: `carrier_ctl.py dump` of `nfsb_verify`, `nvt_dm_check_nfsb`,
   and `selinux_state`. Compare the function bytes with the lab build.
2. SELinux control from the carrier instead of a policy reload.
3. The `nfsb_verify` patch and a custom NFSB loop mount
   ([38](38-runtime-verifier-patch-2026-11-20.md),
   [40](40-nfsb-mount-check-2026-11-20.md),
   [43](43-nfsb-dm-mapping-2026-11-22.md)–[45](45-custom-nfsb-mount-2026-11-22.md)).
4. Hardware control such as the `ndp_led` backlight
   ([39](39-ndp-led-pwm-backlight-2026-11-20.md)). This comes last because
   the drivers differ by board.

Rules:

- Every kernel patch uses `carrier_ctl.py poke --expect` with the bytes read
  in step 1. The tool refuses the write if the live bytes differ.
- A build whose function bytes differ from every known build gets a dump and
  an offline review first, never a patch guessed from another build.
- Gate: each primitive works, and a cold boot returns the stock bytes.

### U2: `libfwup` verify-only harness (T2)

Move [doc 64](64-libfwup-signature-verify-bypass-035-2026-12-14.md) from
**INFERRED** to **VERIFIED** without a flash write. A small harness loads
`libfwup` and calls `nvtfw_verify_whole_image` on a stock package and on a copy
with a changed signature byte.

- Gate: the stock package passes and the copy fails. The harness never calls
  an entry point that writes.
- Doc 64 keeps its rule: no turnkey signature-defeat payload in the tree.

### U3: persistent overlay (T2)

Document one overlay layout for both hook styles, following
[doc 54](54-ssh-dropbear-verify-v010026-2026-12-12.md) and
[doc 55](55-cactarium-install-verify-v010026-2026-12-12.md): a writable tree
under `/mtd_rwarea/apdat`, bind mounts from `root_boot.sh`, and an off switch.

Gate: the overlay survives two cold boots, and creating the off-switch file
restores the stock view on the next boot.

### U4: end-to-end guide

One guide from stick to root, persistence, carrier, and overlay, with the
rollback for each step. Model-specific differences point to the support
matrix in section 5.

Gate: the maintainer follows it from a clean state (persistence removed, USB
stick only) and needs no step the guide leaves out.

### U5: update survival (**OPEN**)

The `50PUS7810/12` on `V056.010.026.001` reads `customer_env.sh`. The
`V056.010.032.001` and `V056.010.035.001` reports do not
([doc 24](24-swdl-telnet-persistence-2026-11-11.md),
[doc 74](74-tpn256e-55pus8500-62-root-swdl-persistence-2026-12-29.md)). A
vendor update can remove a hook without notice.

- Record the persistence state before and after each update in the U0 report.
- Map the auto-update setting and the update trigger before writing any
  advice on blocking updates.

## 5. Support matrix

One row per firmware, filled from the maintainer's runs and from field
reports. **UNMEASURED** means no data yet.

| Model | Firmware | Hook | `modules_disabled` | Carrier (U1) | Level 3.5 (U1b) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `55PUS8000/12` | `TPA256E_V056.002.236.191` | `customer_env.sh` | `0` | **VERIFIED** ([37](37-kernel-carrier-level-3-5.md)) | **VERIFIED** (partial; docs 38–45) |
| `55PUS8000/12` | `TPN256E_V056.010.032.001` | `/swdl/telnet/telnetd` | `0` | **VERIFIED** (reads only; [evidence](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2027-01-01-lab-ota-032.md)) | UNMEASURED |
| `50PUS7810/12` | `TPN256E_V056.010.026.001` | `customer_env.sh` | `0` ([50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md)) | UNMEASURED | UNMEASURED |
| `55PUS8450/12` | `TPN256E_V056.010.032.001` | `/swdl/telnet/telnetd` | UNMEASURED | UNMEASURED | UNMEASURED |
| `55PUS8500/62` | `TPN256E_V056.010.035.001` | `/swdl/telnet/telnetd` | UNMEASURED | UNMEASURED | UNMEASURED |
| `55PQS8501/12` | `066.002.126.131` | `/swdl/telnet/telnetd` | UNMEASURED | UNMEASURED | UNMEASURED |
| `43PUS7608/12` | `236.006.169.001` | `customer_env.sh` | UNMEASURED | UNMEASURED (needs non-KCFI mode) | UNMEASURED |

## 6. Outside this track

- The `eburner`/`kerupm` update environment
  ([doc 29](29-update-package-map.md), [doc 31](31-app-update-gate-2026-11-14.md)).
  `eburner` is a plain, unsigned arm64 uImage, and what starts it is
  **OPEN**. A live test can leave the eburner flag set, so it belongs on the
  recovered original lab board. The `TPN236E` packages have no `eburner`
  ([doc 35](35-tpn236e-169001-static-2026-11-15.md)).
- Boot-area, `p9`, and NFSB writes, and any programmer work (doc 25 Phases R
  and D).
- Secure world and DRM keys (doc 25 Level 5).
