# 50PUS7810/12 TPN256E V056.010.026.001 evidence

Status: **external report; redacted excerpts.** Notes 62–63 were collected later
on the same unit after the OTA to `V056.010.035.001`.

Target:

| Field | Value |
| :--- | :--- |
| Model | Philips `50PUS7810/12` |
| Chassis | `TPN256E` |
| Firmware | `TPN256E_V056.010.026.001` (build date `2026-07-01`); `V056.010.035.001` for notes 62–63 |
| SDK | `20260622-1dad722fdc1-sdk000.081MP20.PPR5.024` |
| Kernel | `6.1.124-gd063554eebf5-ab6 aarch64` |

Files, grouped by the research doc they support:

### doc 50 — CDP shim without the DevView PIN

| File | Purpose |
| :--- | :--- |
| [boot-hashes.txt](boot-hashes.txt) | SHA-256 of `mmcblk0boot0`, `mmcblk0boot1`, `mmcblk0p9` (misc), `mmcblk0p11` (nvm_dat), `/proc/cmdline` on this unit. `boot0 == boot1`; `boot0` matches the public lab's documented post-update `boot0`. |
| [cdp-targets.txt](cdp-targets.txt) | Live `GET /json/version` and `GET /json` from the respawned browser after the WRAPPER shim was installed. Page IDs rolled from the capture time; shape is stable. |
| [live-cmdline.txt](live-cmdline.txt) | `/proc/<pid>/cmdline` of the respawned `./bin/browser.out`, confirming the three injected flags (`--remote-debugging-port=9222 --remote-debugging-address=0.0.0.0 --remote-allow-origins=*`). |
| [customer_env.sh.additions](customer_env.sh.additions) | The exact bytes appended to `/mtd_rwarea/apdat/customer_env.sh`: the `WRAPPER` export and the delayed `iptables :9222` add. |
| [listening-ports-before-after.txt](listening-ports-before-after.txt) | `netstat -ltn` diff for a plain-boot vs post-install boot: only `:9222` is new. |
| [devview-diff.txt](devview-diff.txt) | Before/after DevView-open process and port snapshot. Confirms DevView adds nothing local until a validated PIN exchange. |

### doc 54 — Dropbear SSH reproduction

| File | Purpose |
| :--- | :--- |
| [dropbear-build-verify.txt](dropbear-build-verify.txt) | Build command, compiler/host environment, patch applied, result binary properties (static-pie aarch64, 773,848 B, sha256 `7212800a…`), and the delta vs doc 23's `0f1fa428…` reference. |
| [dropbear-cold-boot.txt](dropbear-cold-boot.txt) | Post-cold-boot verification: `:2222` listening, `/root` tmpfs 700, SSH login returns `uid=0(root)`, dropbear process cmdline, root_boot.sh line numbers for the opt-block and the Cactarium block. |

### doc 55 — Cactarium replacement launcher

| File | Purpose |
| :--- | :--- |
| [cactarium-cold-boot.txt](cactarium-cold-boot.txt) | Post-cold-boot verification: services listening, Cactarium supervisor + server pids, `PHI/page` bind-mount from `/dev/nvt-part-name/sw_dl`, abridged `/api/state`, abridged phi-hook boot events (`list-sources n=5`, `list-apps n=18` with country `FI`, `wake reason=boot`, `show reason=wake`), SELinux policy sha, memory state. |

### doc 56 — USB networking modules gap

| File | Purpose |
| :--- | :--- |
| [usb-networking-modules-absent.txt](usb-networking-modules-absent.txt) | Complete `lsmod` output (39 modules, none USB-net), `/mtd_apexe/board/modules/` inventory, vermagic from shipped `.ko`s (`6.1.124-gd063554eebf5-ab6 SMP preempt mod_unload modversions aarch64`), and confirmation that `/lib/modules`, `/proc/config.gz`, and any USB-net driver are absent. |

### doc 57 — firmware integrity in the boot chain

| File | Purpose |
| :--- | :--- |
| [fw-integrity-runtime-A.txt](fw-integrity-runtime-A.txt) | `/proc/cmdline`, `/proc/mounts`, `/proc/filesystems`, `uname -r`, SELinux enforce/policyvers, `/sys/kernel/security/` listing. |
| [fw-integrity-runtime-B.txt](fw-integrity-runtime-B.txt) | `/proc/kallsyms` greps for `verity_`/`dm_verity`/`fsverity_`/`ima_`/`evm_`/`integrity_`/`module_sig_check`; `dmsetup` absent; dm sysfs probe; `/proc/config.gz` probe. |
| [fw-integrity-runtime-C.txt](fw-integrity-runtime-C.txt) | `/dev/mapper/` listing, dm node `stat`, broad verify/sign kallsyms sweep, `dmesg \| head`. |
| [fw-integrity-runtime-D.txt](fw-integrity-runtime-D.txt) | NFSB / `nvt_*` kernel symbols, `/dev/nvt-part-name/` partition layout, init-script locations. |
| [fw-integrity-runtime-E.txt](fw-integrity-runtime-E.txt) | Partial dm/partition probe (truncated when Dropbear wedged; superseded by F). |
| [fw-integrity-runtime-F.txt](fw-integrity-runtime-F.txt) | Post-recovery dm slaves, `/dev/root` resolution, mounts audit, `sha256sum` of live `libfwup.so.4.0` / `libmgr_cust.so`. |
| [fw-integrity-runtime-G.txt](fw-integrity-runtime-G.txt) | SELinux mode confirmation, `framework-daemon` → `libfwup` linkage, OTA staging dirs (`/swdl`, `/mtd_tmpdat/ota/`). |
| [fw-integrity-runtime-H.txt](fw-integrity-runtime-H.txt) | Read-only NFSB dm-geometry: `dm-0` maps `raw − 4 KiB` (strips the NFSB header exactly), the post-squashfs tail is ~75× too large to be a hash tree, and dm sysfs `name`/`uuid` return EIO (custom `nfsb` target). Leans toward validate-at-setup + linear remap (doc 57 §6.4). |
| [fw-integrity-nfsb-header-fs.txt](fw-integrity-nfsb-header-fs.txt) | Hexdump of the extracted `fs0` NFSB header: magic `NFSB`, v3.1, sha256 root digest, salt, 256-byte signature blob. |
| [fw-integrity-updater-decompile.txt](fw-integrity-updater-decompile.txt) | Fresh Ghidra 12.2 pseudocode of `nvtfw_sec_verify_whole_img_sign` (RSA-2048/PSS/SHA-256), its caller `nvtfw_verify_whole_image`, and `nvtfw_enable_secure_boot` (compiles to `return 1`). Appended at the end: the RSA-2048 **public** key (`pub_key`) recovered from `libmgr_cust.so` at offset `0xf17fc`, DER SHA-256 `0bed3a5d…dfad8b`. Carried as text because the repo ignores `*.pem`. Public by design — enables verification, not forgery. |

### doc 62 — live raw eMMC dump on 035

| File | Purpose |
| :--- | :--- |
| [live-raw-partition-manifest.txt](live-raw-partition-manifest.txt) | Read-only manifest of 26 dumped partitions (sizes, entropy, type verdict, firmware-partition hashes; device-unique partitions redacted). |

### doc 63 — key handling: TEE vs normal-world

| File | Purpose |
| :--- | :--- |
| [ld-preload-keytrace-summary.txt](ld-preload-keytrace-summary.txt) | Redacted `LD_PRELOAD` trace method, `TEEC_InvokeCommand` histogram, and the key-handling conclusion; no key bytes, IV, certificate, or device IDs. |

## Redactions

Per [REDACTION.md](../REDACTION.md):

- LAN IPs replaced with `192.0.2.10` (TV) and `192.0.2.44` (PC).
- MAC addresses / BSSID replaced with `02:00:00:00:00:00`.
- Hostname `n22074_linux_tk` retained (model-generic, not device-unique).
- PID numbers from the live capture retained (not identifying).
- `/etc/shadow` first line retained (`root::::::::`) as it confirms the
  already-public empty-root-password finding.
- Cactarium per-device pairing credentials (`jointspace.user`,
  `jointspace.pass`) are **not** included; those are device-local secrets.
- The vendor JointSpace application secret is **not** included; per the
  REDACTION rule for vendor secrets, it is supplied by the user at runtime.
  The well-known community value documented in `haphilipsjs` / Home
  Assistant's `philips_js` is what works for pairing on this unit, as
  documented in doc 08.
- The firmware-signing **public** key is intentionally **included** (as a PEM
  block at the end of `fw-integrity-updater-decompile.txt`, since the repo's
  `.gitignore` excludes standalone `*.pem` files): it is a public key shipped
  in every unit's `libmgr_cust.so`, and publishing it enables signature
  *verification*, not forgery. No private-key material is present anywhere in
  this evidence set.
- `mcul`-telemetry config, `DemoMe` asset JSON, `/etc/passwd`, SELinux
  policy binary, tvmodel.json contents — captured in this session but **not
  published here**; see doc 50's evidence README for the rationale.
