# Documentation Index

Every page carries a status label:

- **VERIFIED** — reproduced on a tested TV or checked against the shipped artifact.
- **REPORTED** — reproduced on hardware by an external contributor, with the unit and firmware named; not independently reproduced by this repo's maintainer.
- **TESTED-NEGATIVE** — attempted and failed; the reason is documented.
- **INFERRED** — follows from evidence but was not directly observed.
- **OPEN** — not resolved.

Current verified state and next gate: [Project status](../project.md). New here? Start
with the [FAQ](../guides/faq.md) and the [model table](../models.md).

Hardware results were produced on the Philips `55PUS8000/12` unless a page names another unit.

The toolkit targets Titan OS on the Novatek NT72690 platform. Other models may differ; reports and PRs are welcome.

## Research

| # | Document | Status | What it answers |
| :-- | :--- | :--- | :--- |
| 01 | [Boot chain: XBoot -> ATF -> Linux](01-boot-chain-xboot-atf.md) | VERIFIED | Why there is no interactive U-Boot and what the serial log shows. |
| 02 | [Flash layout and partitions](02-flash-layout-and-partitions.md) | VERIFIED | The 40-partition map, p9/p11/p20/p31/p36, and the two different `boot0`s. |
| 03 | [Firmware container: TIMG/TIMGPKGVER40/PIMG/NFSB](03-firmware-container-timg-pimg-nfsb.md) | VERIFIED | Classic `TIMG` and `TIMGPKGVER40` layouts, MD5 vs RSA/SHA-256, `enc=gzip`, VER40 vendor encryption. |
| 04 | [U-Boot-style NVM format](04-uboot-nvm-format.md) | VERIFIED | `nvm_ubootdat.data`, dual CRC32, variables, `mds_mode`. |
| 05 | [USB autorun hook](05-usb-autorun-hook.md) | VERIFIED | `S21idtv.sh` -> `run.sh` -> `quick_debug/menu auto` -> `eval`. |
| 06 | [Persistence via `customer_env.sh`](06-persistence-customer-env.md) | VERIFIED | The writable boot hook and its ordering constraint. |
| 07 | [Hardware `SERV.U`](07-hardware-serv-u.md) | VERIFIED / TESTED-NEGATIVE | Pinout, electrical tests, and why serial RX is dead. |
| 08 | [JointSpace API](08-jointspace-api.md) | VERIFIED | Local control, pairing, Ambilight, and the `tvtype: consumer` wall. |
| 09 | [Service mode (SAM)](09-service-mode-sam.md) | VERIFIED | Remote sequences, NVM/channel/EDID export-import, dealer options. |
| 10 | [Channel maps](10-channel-maps.md) | VERIFIED | `chanLst.bin`, CRC-16/MODBUS, `usr/`. |
| 11 | [Network telemetry](11-network-telemetry.md) | VERIFIED | Ad auctions, ACR, captive-portal pings, OTA endpoints. |
| 12 | [Verified findings and dead ends](12-verified-findings-and-dead-ends.md) | VERIFIED | One-page truth table and the paths that failed. |
| 13 | [Webview, launcher, and native IPC](13-webview-launcher-ipc.md) | VERIFIED / INFERRED | Chromium/Opera webview (112 UA / 124 CDP), OIPF, loopback, BrowserIpcPluginClass, developer menu, TLS pinning. |
| 14 | [App framework and startup surface](14-app-framework.md) | VERIFIED | `nvt.app.ini`, `idtv`/`nbrowser`, local UI/keyboard assets, `/swdl` overlay. |
| 15 | [SELinux runtime control](15-selinux-runtime-control.md) | VERIFIED / WORKING | Whole-policy `dd` load, v33 all-types-permissive policy at boot, working `mounton`, Settings/menus verified after cold boot; `setenforce` remains `EINVAL`. |
| 16 | [Kernel, module, and hardware control surfaces](16-kernel-and-hardware-control.md) | VERIFIED / PERSISTENT SELOFF | Vendor `.ko` files, unsigned module load, verified kernel code execution and `selinux_state` read/write, persistent seloff boot payload with kill switch, plus hardware nodes. |
| 17 | [Runtime NFSB bypass: raw SquashFS mount](17-runtime-nfsb-squashfs.md) | VERIFIED | Direct read-only SquashFS mount at offset `0x1000`; the verifier and dm-verity guard the `nfsb` mount; flash/boot remain blocked. |
| 18 | [Live inventory](18-live-inventory-2026-11-09.md) | VERIFIED / OPEN | Boot, SELinux, mounts, device nodes, TEE, dm-verity, and tooling on the live unit. |
| 19 | [Control surfaces](19-phase-b-control-surfaces-2026-11-09.md) | VERIFIED / OPEN | Measured `ntkmem` ABI, V4L2 HDMI, GPIO lines, and the per-node probe order. |
| 20 | [USB stateproof](20-usb-stateproof-2026-11-10.md) | VERIFIED / OPEN | A non-resetting autoscript writes boot state to the stick. |
| 21 | [Install prefix](21-install-prefix-2026-11-10.md) | VERIFIED | A static tool runs from `/mtd_rwarea/apdat/opt`. |
| 22 | [Install persistence](22-opt-prefix-persistence-2026-11-10.md) | VERIFIED | The prefix and `PATH` survive a cold boot with the USB removed. |
| 23 | [Dropbear SSH](23-dropbear-ssh-2026-11-10.md) | VERIFIED | Static key-only SSH on `:2222` survives a cold boot. |
| 24 | [Firmware variant: `/swdl/telnet/telnetd`](24-swdl-telnet-persistence-2026-11-11.md) | REPORTED | A later `TPN256E` firmware dropped `customer_env.sh`; the vendor `/swdl` seam restores USB-less persistence. |
| 25 | [Deep jailbreak roadmap](25-deep-jailbreak-roadmap.md) | PLAN / STARTED | The 8000 lab ladder, Level 3.5 vs Level 4, field-unit rules, and the recovery gate. |
| 26 | [Recovery engineering](26-recovery-engineering.md) | PLAN | Boot-area, eMMC ISP/JTAG, UART RX, restore test, and stop conditions. |
| 27 | [55PUS8450/12 portability](27-8450-portability.md) | REPORTED / PLAN | Field-unit differences, read-only comparison, and `/swdl` persistence proof. |
| 28 | [Boot image map](28-boot-image-map.md) | VERIFIED (read-only) | Protected A/B secure slots, plain `p21` `kerupm` upgrade kernel, `p1/p2` UMFG slots, and the `p9` slot map. |
| 29 | [Update package map](29-update-package-map.md) | VERIFIED (local package) | Package-to-live component match; signed secure components; plain `kerupm`; RAM update environment and the MD5-only burner. |
| 30 | [Update path: package map, burner checks, and the dump-only test](30-update-path-2026-11-14.md) | VERIFIED / INFERRED | Component map, MD5-only burner checks, live slot matches, and the prepared dump-only test package. |
| 31 | [App-layer update gate: `/swdl` trigger and RSA verification](31-app-update-gate-2026-11-14.md) | VERIFIED (hardware) / TESTED-NEGATIVE (slot 0) | Genuine VER40 USB update wrote slot 0/boot0; the live boot stayed slot 1/boot1 with `lnikauth pass`; slot 0 fails `lnikauth` (48). RSA remains the modified-package barrier. |
| 32 | [NDAL V4L2 reset path and the eburner retries](32-ndal-v4l2-reset-2026-11-14.md) | VERIFIED (static) / TESTED-NEGATIVE / OPEN | The exact control (`0x0f170f1f`), `/dev/video24`, the classic eburner USB-image initramfs, the p9 metadata layout, and the open eburner entry trigger. |
| 33 | [70PUS8108/60 (TPN236E) network surface](33-tpn236e-70pus8108-network-surface-2026-11-14.md) | REPORTED | Read-only port and JointSpace 6.1 probes on a 2023 TPN236E unit: no root entry vector, an unauthenticated `1926` control surface, the corrected POST `503`, and `8883`/`:7788` closed on default boot. |
| 34 | [43PUS7608/12 (TPN236E) field scan and static notes](34-tpn236e-43pus7608-2026-11-14.md) | REPORTED / INFERRED / OPEN (135.001 hash) | Second TPN236E field scan (`236.006.169.001`): eight open ports, expired MQTT cert, `:7788` closed on default boot, no network entry; external `169.001` artifact verification; exact `135.001` hash still open. The physical entry is live-verified in note 42. |
| 35 | [43PUS7608/12 169.001 artifact and static follow-up](35-tpn236e-169001-static-2026-11-15.md) | REPORTED (external) | ZIP/autorun SHA-256, 19/19 stored MD5, verified PIMG offsets; `stbc_emmc` 8051, `xboot` second layer, no `eburner`; no CDP on default boot; `msg_server` local root queue. |
| 36 | [43PUS7608/12 169.001 corrections and local access findings](36-tpn236e-169001-corrections-2026-11-16.md) | REPORTED (external) | Issue #8 corrections: `msg_server`/`cmd_daemon` labels, `initrc_t`, active `cmd_daemon`; serial root candidate; USB-gated CDP; SELinux groups; `core_helper` refuted. Physical/local only. |
| 37 | [Level 3.5: reusable kernel carrier](37-kernel-carrier-level-3-5.md) | VERIFIED (hardware) | KCFI-aware merge into the vendor `ndp_logo.ko`, a sysfs mailbox, runtime symbol resolution, 64-bit read/write/call, live load and reads, rollback and reboot. Direct verifier patch, mount-path check, full dm mapping, and dm-verity data path verified. |
| 38 | [2026-11-20 runtime verifier patch](38-runtime-verifier-patch-2026-11-20.md) | VERIFIED (hardware) | Direct `nfsb_verify` patch: pristine header accepted, modified signature rejected, patched function accepts it; reboot restores the original. Full NFSB dm mapping verified in 43 and the dm-verity data path in 44. |
| 39 | [2026-11-20 ndp_led PWM backlight](39-ndp-led-pwm-backlight-2026-11-20.md) | VERIFIED (hardware) | Exported `KER_LED_PWM_HWFR_Get_Duty`/`Set_Duty`: channel 0 duty 20000/offset 105, dim to 10000, restore; reboot returns the default. |
| 40 | [2026-11-20 NFSB mount-path verifier](40-nfsb-mount-check-2026-11-20.md) | VERIFIED (hardware) | `nvt_dm_check_nfsb` rejects a modified loop copy unpatched and accepts it after the `nfsb_verify` patch; the full dm mapping is verified in 43. |
| 41 | [55PUS8108/12 FZ1A on 169.001](41-tpn236e-55pus8108-2026-11-21.md) | REPORTED (hardware), VERIFIED (offline) | Passive SERV.U boot output, native process observations, eMMC backup coverage, a stored board-family template, ARM VM loader results, USB diagnostics, browser playback and source inventory. |
| 42 | [43PUS7608/12 USB flag -> CDP -> RPC injection -> root](42-tpn236e-43pus7608-rpc-injection-root-2026-11-21.md) | REPORTED (live) / OPEN (55PUS8108 probe) | The USB flag opens CDP; the launcher RPC bridge injects a shell command as `idtv`; `customer_env.sh` grants root. A stick-free reboot also reproduced root and both listeners. A second static sink and the adID telemetry leak are recorded. |
| 43 | [Full NFSB dm mapping](43-nfsb-dm-mapping-2026-11-22.md) | VERIFIED (hardware) | `nvt_dm_setup_linear` and `nvt_dm_setup_nfsb` build the `linear` and `verity` targets; a read-only loop copy mounts the stock SquashFS. The header field map and target params are recorded. The dm-verity data path is verified in 44. |
| 44 | [2026-11-22 dm-verity data path](44-nfsb-verity-data-path-2026-11-22.md) | VERIFIED (hardware) | A modified data block reads through the verity device after the tree is recomputed and the header root digest is replaced; the stock tree/digest still returns EIO. A custom NFSB image is mounted in 45. |
| 45 | [2026-11-22 custom NFSB mount](45-custom-nfsb-mount-2026-11-22.md) | VERIFIED (hardware) / one-block edge explained | A host-built SquashFS + NFSB header/tree mounts read-only through `nvt_dm_setup_linear` + `nvt_dm_setup_nfsb`. One data block has zero hash levels; the root is `H(salt\|\|data)` and there is no tree block. |
| 46 | [2026-11-22 Level 4 boot-chain map](46-level4-boot-chain-map-2026-11-22.md) | READ-ONLY MAP / TESTED-NEGATIVE (A/B) | A/B pair, static VTBL/NVHC/U-Boot, encrypted XBoot, 260-byte component trailers, the app-layer secure-boot stub, and the eMMC boot-part switch. The A/B switch to slot 0 is negative; slot 0 is not licensed; the recovery is p9 DBFG 2 + `EXT_CSD 0x50` (48). |
| 47 | [Titan OS control field reports: 55PML9019/12 and 77OLED759/12](47-titanos-control-field-reports-2026-11-22.md) | REPORTED | External control-surface reports: JointSpace 6.1, Titan OS MQTT, DIAL, Wake-on-LAN, Ambilight Off node 300, and JointSpace stability. No root conclusion. |
| 48 | [2026-11-22 A/B switch failure](48-ab-switch-failure-2026-11-22.md) | TESTED-NEGATIVE / RECOVERY | Slot 0 fails `lnikauth`; `BC over limit`; the old slot 1/boot1 is licensed; recovery p9 DBFG 2 + `EXT_CSD 0x50`; eMMC write needed. |
| 49 | [55PQS8501/12 (NT72690E 2026): SELinux exec-transition bypass, display-layer wall](49-nt72690e-2026-selinux-exec-transition-2026-11-24.md) | REPORTED (hardware) / TESTED-NEGATIVE (display takeover) | New 2026 platform generation: cloud-first `idtv` (not the local `PHI/page` path), JointSpace 403-everything, DNS-over-HTTPS defeats a local redirect. `chcon` an ELF to an exec type then `execve()` it (never source a script) crosses a `runcon`-denied SELinux transition, two hops `initrc_t` -> `appmgr_t` -> `tpvopera_t`, reaching a working CDP target. Display takeover fails: fixed three-layer DirectFB/SaWMan stacking pins a second instance to a small top-left surface; no flag or env var tried moved it. |
| 50 | [50PUS7810/12: new TPN256E firmware + Chrome DevTools without DevView PIN](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md) | REPORTED | USB autoroot + `customer_env.sh` persistence verified on `V056.010.026.001`; CDP enabled via `WRAPPER` env-var shim; `boot0 == boot1` on this unit. |
| 51 | [DevView protocol, launcher qa-test-bundle loader, NetTV debug gate file](51-devview-protocol-and-qa-loader-2026-12-12.md) | REPORTED | Captures the full DevView `/tv/api/devices/{link,check}` protocol; finds an unauthenticated `qa-test-bundle.js` JS-injection point in the launcher shim (`setTimeout` → `<script src=file:///mtd_rwarea/titanos/mqttv/qa-test-bundle.js>` 8 s after init); decompiles `SocMwFactoryMgr::FactorySetNetTVDebugFlag` to prove the NetTV debug gate is the single file `/mnt/browser/nettv/enable_debug_port`; shows the stock SELinux policy blocks both the direct `touch` from `initrc_t` and the RPC Set from `framework-daemon`'s domain (SR:1 chain explained). 1,406-entry `window.Rpc*` catalog snapshot. Reads `FactoryUartMode`, `FactoryModeEnable`, `FactoryMode`, `virgin mode`. |
| 52 | [Permissive v33 policy loaded on `V056.010.026.001`; NetTV debug gate file created](52-permissive-v33-and-nettv-debug-gate-2026-12-12.md) | REPORTED | Public doc 15's build recipe reproduces unchanged on this newer `TPN256E` firmware (stock `policy.30` is byte-identical: sha `b006903773993f56…`). Built `policy.33.perm.bin` (252,211 B, 1120/1120 types permissive), loaded with `dd → /sys/fs/selinux/load`; `/sys/fs/selinux/policy` sha flips from `1459fe3888…` to `44fd129a79…`. The gate file from doc 51 now creates cleanly (`touch /mnt/browser/nettv/enable_debug_port` succeeds under the permissive policy; was denied under stock). Side effect: a new `service_worker` CDP target appears for `https://app.titanos.tv/sw-custom.js` after the browser respawns with the gate present. Persisted via `customer_env.sh` block; rollback is a single `mv`. |
| 53 | [UART RX software path mapped on `V056.010.026.001` — handoff for hardware verification](53-uart-rx-software-path-handoff-2026-12-12.md) | REPORTED (software only) | Maps the full RPC chain `setup.factory.EnableUartRx` → `CSetupPlugin::SetFactoryUartMode` → `CFactoryImpl` → `SocMwFactoryMgr::setFactoryUartMode` → `TTUI_FACT_SetUartMode`; JSON key is `FactoryUartMode`; a `Factory_Cmd_Impl_CheckUartRxCommand` parser (780 B) sits on the RX path. Under the stock policy the setter returns `SR:1` (same `framework-daemon` SELinux denial pattern as the NetTV debug flag in doc 51). Under doc 52's permissive policy the analogous call should succeed — not exercised in this session by request, left as a hardware handoff: anyone opening the `SERV.U` header can flip the flag and retry doc 12's "RX never received a byte" test. |
| 54 | [SSH + Dropbear on V056.010.026.001](54-ssh-dropbear-verify-v010026-2026-12-12.md) | REPORTED | External reproduction of doc 23 on a second chassis/firmware (`50PUS7810/12`, `TPN256E_V056.010.026.001`). |
| 55 | [Cactarium install on V056.010.026.001](55-cactarium-install-verify-v010026-2026-12-12.md) | REPORTED | Second confirmed install of `pedramteymoori/cactarium` on `TPN256E`: deploy + pair + replacement launcher cold-boot verified. |
| 56 | [USB networking modules gap on V056.010.026.001](56-usb-networking-modules-gap-v010026-2026-12-12.md) | REPORTED / OPEN | TV ships no USB-net drivers; vermagic captured for `6.1.124-gd063554eebf5-ab6`; handoff for anyone with matching GPL source. |
| 57 | [Firmware integrity in the boot chain on V056.010.026.001](57-firmware-integrity-chain-v010026-2026-12-12.md) | REPORTED / OPEN | Where integrity is actually enforced on `TPN256E`: encrypted BootROM/`xboot`/`secos`/`kernel` (OTP root, entropy ≈ 8.0, not inspectable); a Novatek-proprietary **NFSB** dm-wrap over every RO partition (sha256 root + RSA-sized signature in a 4 KiB header; per-block enforcement not decidable from a running system); userspace **RSA-2048/PSS/SHA-256** OTA verification in `libfwup.so.4.0`, loaded only by `framework-daemon` and gated by a `return 1` `nvtfw_enable_secure_boot`. None of mainline `dm-verity`/`IMA`/`EVM`/module-sig active; `.builtin_trusted_keys` empty. Decompilation re-derived fresh in Ghidra 12.2. |
| 58 | [Custom-firmware feasibility on V056.010.026.001](58-custom-firmware-feasibility-v010026-2026-12-12.md) | REPORTED | Feasibility conclusion from doc 57: custom **userspace** firmware already works (persistent root + unsigned kernel modules + bind-mount overlay, no signature defeated); a self-signed **boot image** is blocked at the OTP-fused encrypted boot chain. Custom kernel *code* via modules = yes; custom kernel *image* = no. Also corrects doc 57 §8.2 — the NFSB enforcement test is an intrusive live-eMMC write, not a passive probe. |
| 59 | [`/swdl` override hook: root persistence surviving OTA + TIMGPKGVER40](59-swdl-override-persistence-ota-ver40-2026-12-13.md) | REPORTED | From V056.010.032.001 `run.sh` drops the `customer_env.sh` hook but keeps the stronger stock `/swdl` override (`run_custom_impl.sh`, byte-identical 026/032/035): runs as root in `initrc_t` at ≈2 s uptime under stock-enforcing SELinux, execs `/swdl/telnet/telnetd` + `/swdl/ftp/*` and bind-mounts `/swdl/*` over RO firmware. A full toolkit migrated onto it **survived a live OTA 026→035 with no re-root**. 032 is a real maintenance update, not anti-mod. 035 is **TIMGPKGVER40** (AES-256-CBC payloads; same `libfwup` key as classic 026/032, read at runtime, never committed); classic fs partitions are plain gzip→NFSB→SquashFS. `libmali` unchanged (Bifrost `r47p0`). |
| 60 | [NAM/NPC `generic` shortcut local URL launch](60-nam-generic-shortcut-local-launch-2026-12-14.md) | REPORTED / VERIFIED (static + runtime on lab) | A local ARMHF client registers with `libnam.so` and invokes AppManager's `generic` shortcut to open an arbitrary URL in the resident `nbrowser` PID under SELinux Enforcing. Includes the request ABI and `tools/nam_shortcut.c`; static match on lab `056.002.236.191` (`libnam` `v1.2.22`, `generic=y`). Lab runtime 2026-12-14: pid 981, state `1`→`3`, local HTTP GET; repeat launch while state `3` fails. |
| 61 | [Novatek native video: HDR0, rect-clip, decoder ownership](61-novatek-native-video-hdr-rect-clip-2026-12-14.md) | REPORTED / VERIFIED (static + runtime) | Native OMX VP9/HEVC/AV1 path without NPC reservation, 48-byte `HDR0` metadata packet, `rect-clip` window/crop, Opus audio and AAC→Opus finding, and decoder ownership. Static matches in lab `libgstnvtomx.so`, `libgstnvtsink.so`, `gstomx.conf`; lab runtime 2026-12-14 verified VP9/HEVC/AV1/4K VP9/AV1/HEVC decode including 4K60/4K120 HEVC (30/30, dropped 0), HDR0 PQ/HLG events, rect-clip readback, Opus audio, and `/dev/video11` fallback; AAC sustained output, physical 4K60/4K120 cadence, HLG badge, Ambilight following, and foreground/media-lock policy OPEN. |
| 62 | [Live raw eMMC dump on V056.010.035.001: at-rest encryption confirmed, newly-readable partitions, keystore is wrapped](62-live-raw-emmc-at-rest-035-2026-12-14.md) | REPORTED | Dumped 26 partitions live (read-only, 26/26 on-TV `sha256` verified) and **confirmed** doc 57's inferred boot-stage encryption on the device itself: uImage *headers* are plaintext (build IDs/dates), but `secos`/`kernel`/`fdt` *payloads* are encrypted (kernel payload entropy 8.000; `secos` payload byte-identical to the OTA's encrypted bytes; no `d00dfeed`). **New** readable content: `aq`/`pq`/`frc_fw` tuning filesystems (ext4/ext2 via `debugfs`, no mount), the plaintext `ddrcfg` DDR-training script, 1920×1080 boot-logo JPEGs. The `devcfg` keystore is a readable ext4 FS but **every key is wrapped at rest** (Novatek `NV`/`0x4E56` container, entropy ≈ 7.8–8.0; zero cleartext PEM/DER private keys) — dumping it is not a key compromise; unwrap needs the OTP-rooted TEE key. A/B banks identical after flash except `boot0`≠`boot1`. Does not change doc 57/58. |
| 63 | [Key handling: TEE-backed DRM vs normal-world device identity (live LD_PRELOAD trace)](63-key-handling-tee-vs-normalworld-ldpreload-035-2026-12-14.md) | REPORTED | Settles doc 62's "can a memory dumper recover the keys?": **two tiers**. DRM keys (Widevine/PlayReady/FairPlay) go through **OP-TEE** (`libes2tee` → `TEEC_InvokeCommand`; 58 TEE calls observed at boot incl. via `load_ta_sec`) — plaintext never in normal-world memory, not recoverable even with kernel code-exec (hardware TrustZone boundary). Device **identity** keys go through normal-world OpenSSL AES-128-CBC in `libmgr_cust` — a fail-safe `LD_PRELOAD` interposer ([tools/evp_hook.c](https://github.com/abbguslof/philips-titanos-tools/blob/main/tools/evp_hook.c), injected via the stock `/swdl/framework-daemon` slot with a `/proc/self/exe` spoof, reversible) captured the key live; it decrypts the `PSTVK*` bundles to the device certificate + `privateKey.pem` (an ECDSA P-256 **Matter/IoT device attestation identity**, used via `APP_MGR_IMMatterP_*`). So with root the device identity is recoverable, DRM content keys are not. An offline test corrected an earlier guess: the vendor backend's `TitanOS-Signature` is a **separate HMAC-SHA256 over the body keyed by a symmetric "DM key"** (not this P-256 key; DM key not located across 69 candidates). No DRM circumvention implied. |

## Guides

| Guide | Use it when |
| :--- | :--- |
| [FAQ](../guides/faq.md) | You want a short answer before reading the deep pages. |
| [What root unlocks](../guides/what-root-unlocks.md) | You want the concrete capabilities after the `uid=0` shell. |
| [Firmware acquisition](../guides/firmware-acquisition.md) | You need the package for your own model, including the historical curl example. |
| [Firmware extraction](../guides/firmware-extraction.md) | You have a `.pkg` and want the rootfs/application filesystems. |
| [USB autoroot](../guides/usb-autoroot.md) | You want an ephemeral root shell from a cold boot. |
| [Persistent root](../guides/persistent-root.md) | You have root and want it to survive a reboot without the stick. |
| [Recovery gate](../guides/recovery-gate.md) | You are about to write a boot area or the update environment. |
| [Restore to stock](../guides/restore-to-stock.md) | You want to remove the USB path, the persistence hook, or restore NVM. |
| [SAM download from USB](../guides/sam-download-from-usb.md) | You are flashing NVM/EDID/channel data through the service menu. |
| [Testing](../guides/testing.md) | You are changing the tools or payloads. |

## Reference

| Document | Contents |
| :--- | :--- |
| [Partition map](../reference/partition-map.md) | Canonical partition numbers and observed magic. |
| [File formats](../reference/file-formats.md) | NVM, EDID, `chanLst.bin`, `TIMG`/`PIMG`/`NFSB`. |
| [Remote sequences](../reference/remote-sequences.md) | The 12 six-key sequences, with verification status. |
| [Glossary](../reference/glossary.md) | Canonical terms; read this before the research docs. |

## Decisions

- [ADRs](../adr/index.md) — why the repo uses two USB workflows, vendor boot hooks,
  redacted evidence, and a fresh public tree.

The public repo stops at research and root. Product/custom-OS ideas are out of
scope here.

## Evidence and samples

- [Evidence index](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/README.md) — v1-v7 proof runs and UMFG slices.
- [Redaction policy](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/REDACTION.md) — what was removed and why.
- [Samples](https://github.com/abbguslof/philips-titanos-tools/blob/main/samples/README.md) — small, non-identifying factory data.
