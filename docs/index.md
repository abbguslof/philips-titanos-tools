# Philips Titan OS Toolkit

**Jailbreak, root, and reverse-engineering for Philips TVs running Titan OS on
Novatek NT72690.**

![Philips Titan OS Toolkit](assets/banner.svg)

[Start with USB autoroot](guides/usb-autoroot.md){ .md-button .md-button--primary }
[Check your model](models.md){ .md-button }
[Read the deep roadmap](research/25-deep-jailbreak-roadmap.md){ .md-button }
[Open FreeTitan](https://github.com/abbguslof/freetitan){ .md-button }

**Verified on `55PUS8000/12` · 152 tests · release `0.4.31`**

!!! warning "Scope"
    This is an owner-authorized repository for TVs you own. The tested root
    path needs a USB stick and a cold boot. It is not a remote exploit, a
    cloud bypass, a firmware mirror, or a custom OS. Read
    [SECURITY.md](https://github.com/abbguslof/philips-titanos-tools/blob/main/SECURITY.md) before you start.

## Start by goal

| I want to... | Go to |
| :--- | :--- |
| Get a root shell from a cold boot | [USB autoroot](guides/usb-autoroot.md) |
| Keep root after a reboot | [Persistent root](guides/persistent-root.md) |
| Make a web page the TV's home screen | [Make your own launcher](guides/custom-launcher.md) |
| Install FreeTitan for a local home and phone remote | [FreeTitan](https://github.com/abbguslof/freetitan) |
| Remove root and return to stock | [Restore to stock](guides/restore-to-stock.md) |
| Check whether my model is supported | [Supported models](models.md) |
| Understand the boot chain | [Boot chain: XBoot to ATF to Linux](research/01-boot-chain-xboot-atf.md) |
| Read the deepest jailbreak plan | [Deep jailbreak roadmap](research/25-deep-jailbreak-roadmap.md) |
| See what is proven and what is dead | [Verified findings and dead ends](research/12-verified-findings-and-dead-ends.md) |

## Supported models

The `55PUS8000/12` is the verified lab. Other models are external reports with
different limits. The full table is in [Supported models](models.md).

| Model | Firmware | Status |
| :--- | :--- | :--- |
| `55PUS8000/12` | `TPN256E_V056.010.032.001` (earlier `236.191`) | **VERIFIED (lab)** |
| `55PUS8450/12` | `TPN256E_V056.010.032.001` | **REPORTED** |
| `55PUS8500/62` | `TPN256E_V056.010.035.001` | **REPORTED** |
| `50PUS7810/12` | `TPN256E_V056.010.026.001` | **REPORTED** |
| `77OLED760/12` | `058.010.032.001` | **REPORTED** |
| `55PUS9050/12` | `TPN258E_V058.010.032.001` | **REPORTED** |
| `70PUS8108/60` | `TPN236E_V236.004.269.01` | **REPORTED** |
| `43PUS7608/12` | `236.006.169.001` | **REPORTED (root)** |
| [`55PUS8108/12`](research/41-tpn236e-55pus8108-2026-11-21.md) | `236.006.169.001` | **REPORTED** |
| `50PUS8909/12` | `TPN248E_V248.010.000.121` | **REPORTED / OPEN** |
| `55PQS8501/12` | `TV_NT72690E_2026_4K/066.002.126.131` | **REPORTED** |

If your model is missing, open a
[field report](https://github.com/abbguslof/philips-titanos-tools/issues/new/choose).

## Latest research

- [`55PUS8500/62` on `V056.010.035.001`](research/74-tpn256e-55pus8500-62-root-swdl-persistence-2026-12-29.md):
  USB autoroot, `/swdl` persistence with a USB-less `root_boot.log`, and a
  boot-time `iptables -m string` ad block. **REPORTED**, not reproduced.
- [`TPN25.6E LA` full service manual](research/72-tpn256e-service-manual-2026-12-22.md):
  `50PUS7810/12` uses `715GF061C` with `NT72690TBG-8C/W` and Samsung
  `KLM8G1GETF-B041` 8 GB eMMC. Includes `CN131` service-port, EJTAG
  test-point, and eMMC-rail notes.
- [`TPN23.6E LA` service manuals, 2023 and 2024 editions](research/73-tpn236e-service-manuals-2026-12-23.md):
  the 2024 edition (`3122 785 21878`, section 9.8 B, p. 100) assigns
  `715GD542M` to the 81x8 series (`55PUS8108/12`, `70PUS8108/60`) with
  Samsung `KLM4G1FETE-B041` 4 GB eMMC. Sheet 9-8-15 (p. 114) shows `CN131`
  as a side UART connector; the external `SERV.U` identity remains
  **INFERRED**.
- [`SPN25.6E LA` service manual for the `55PUS8000/12`](research/71-spn256e-service-manual-2026-12-22.md):
  confirms the board `TPD.NT72690.PC762 (T)`, SoC `NT72690TBG-8C/S`, 8 GB
  eMMC designator `UE1`, and its `1V8_EMMC`/`3V3_EMMC` rails. The 32-page
  manual has no component-level schematics, eMMC pinout, or debug pin table.
- [WPE WebKit 2.42.5 bring-up on TPN256E](research/70-wpe-webkit-m3-bringup-and-activity-state-bits-2026-12-21.md):
  first composited frames through Mali EGL and Mesa swrast, the `1 << 0`
  activity-state off-by-one, ABI traps, and the setns-wrap gdb recipe.
- [OpenCDM shim over the stock Widevine CE CDM](research/68-opencdm-thunder-shim-widevine-ce-cdm-2026-12-21.md):
  `libocdm.so.0` drives the TV's Widevine CE CDM 16.3/16.4 from WPE EME,
  covers provisioning, licence exchange, key statuses, and software-path
  decryption, without touching the CDM.
- [Panfrost option research for Mali-G52](research/69-panfrost-option-research-2026-12-21.md):
  offline assessment of Mesa Panfrost on TPN256E, the kernel helper gaps, and
  the one-GPU conflict with stock Weston and streaming apps.
- [43PUS7608/12 stick-free CDP on resident `nbrowser`](research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md):
  on the 2023 `TPN236E` unit the PHI launcher is `nbrowser`; a `WRAPPER` shim
  adds `--remote-debugging-port=7788` (no address flag), with four pitfalls and
  a boot-persistent rollback.
- [appmgr debug CLI unlock](research/66-appmgr-debug-cli-unlock-stdin-eof-2026-12-18.md):
  uncommenting two INI lines exposes a debug FIFO, and clearing glibc's cached
  `_IO_EOF_SEEN` flag in `stdin` unblocks the `dbg_input` thread.
- [appmgr SHORTCUT null-deref](research/65-appmgr-shortcut-null-deref-stop-workaround-2026-12-18.md):
  an enabled SHORTCUT whose target is disabled crashes appmgr at boot; keep
  `nbrowser=y` and set `state_of_initialize=STOP` to reclaim ~290 MB.
- [Firmware updater `libfwup` signature-verify](research/64-libfwup-signature-verify-bypass-035-2026-12-14.md):
  static analysis only; the RSA check runs before parsing, and a weak-symbol
  gate plus MD5 fallback offers a root-only bypass that was not hardware-tested.
- [Live raw eMMC dump on V056.010.035.001](research/62-live-raw-emmc-at-rest-035-2026-12-14.md):
  confirms boot-stage payload encryption at rest, maps the newly-readable
  tuning partitions, and shows the `devcfg` keystore is wrapped at rest.
- [Key handling: TEE-backed DRM vs normal-world device identity](research/63-key-handling-tee-vs-normalworld-ldpreload-035-2026-12-14.md):
  DRM keys stay inside OP-TEE; the Matter/IoT device identity key is decrypted
  in normal-world OpenSSL and recoverable with root. A `TitanOS-Signature` DM
  key remains separate and was not located.
- [NAM/NPC `generic` shortcut local URL launch](research/60-nam-generic-shortcut-local-launch-2026-12-14.md):
  a local ARMHF client registers with `libnam.so` and opens a URL in the
  resident `nbrowser` PID; verified at runtime on the lab board
  (state `1`→`3`, same PID, local GET). Repeat launch while state `3` fails.
- [Novatek native video: HDR0, rect-clip, decoder ownership](research/61-novatek-native-video-hdr-rect-clip-2026-12-14.md):
  native OMX playback facts, 48-byte HDR metadata, window/crop control and
  decoder ownership; VP9/HEVC/AV1/4K VP9/AV1/HEVC (including 4K60/4K120 HEVC),
  HDR0 PQ/HLG, rect-clip, and Opus verified on the lab board; AAC output,
  physical cadence, Ambilight, HLG badge, and foreground/media-lock policy
  open.
- [SWDL override persistence across OTA](research/59-swdl-override-persistence-ota-ver40-2026-12-13.md):
  the `/swdl` hook survives a live 026→035 update; TIMGPKGVER40 format. The
  correction in §6 shows 035 is a full rebuild of the 032 tree under SDK
  PPR5.028 (45 `ap` files differ, including same-size recompiles and a changed
  `browser.out`).
- [50PUS7810/12 field report](research/50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md):
  USB autoroot and `customer_env.sh` persistence on `TPN256E_V056.010.026.001`,
  and a CDP shim without the DevView PIN.
- [55PQS8501/12 SELinux exec-transition note](research/49-nt72690e-2026-selinux-exec-transition-2026-11-24.md):
  first field report for the 2026 `NT72690E` generation. USB autoroot and
  `/swdl/telnet/telnetd` persistence worked, cloud-first `idtv`, a `chcon`+exec
  transition into `tpvopera_t`, and a TESTED-NEGATIVE display takeover.
- [A/B switch failure](research/48-ab-switch-failure-2026-11-22.md):
  slot 0 fails `lnikauth`; the old slot 1/boot1 is the licensed pair; the
  recovery is p9 DBFG 2 and `EXT_CSD 0x50`.
- [Titan OS control field reports](research/47-titanos-control-field-reports-2026-11-22.md):
  external JointSpace 6.1, Titan OS MQTT, DIAL, Wake-on-LAN, Ambilight Off node
  300, and JointSpace stability reports. No root conclusion.
- [Level 4 boot-chain map](research/46-level4-boot-chain-map-2026-11-22.md):
  the A/B pair, static VTBL/NVHC/U-Boot slots, encrypted XBoot, component
  trailers, and the eMMC boot-part switch. The A/B switch to slot 0 is
  TESTED-NEGATIVE.
- [Custom NFSB image mount](research/45-custom-nfsb-mount-2026-11-22.md):
  a host-built SquashFS + NFSB header/tree mounts read-only through the runtime
  setup. The one-block case is explained (dm-verity zero hash levels).
- [dm-verity data path](research/44-nfsb-verity-data-path-2026-11-22.md):
  a modified data block reads through the verity device after the tree is
  recomputed and the header root digest is replaced; the stock tree/digest still
  returns EIO. The next target is a custom mountable NFSB image.
- [Full NFSB dm mapping](research/43-nfsb-dm-mapping-2026-11-22.md):
  `nvt_dm_setup_linear` and `nvt_dm_setup_nfsb` build the `linear` and `verity`
  targets; a read-only loop copy mounts the stock SquashFS.
- [43PUS7608/12 RPC-injection root](research/42-tpn236e-43pus7608-rpc-injection-root-2026-11-21.md):
  a USB flag opens CDP, the launcher RPC bridge injects a shell command as
  `idtv`, and the boot hook grants root. A later boot with the stick removed
  reproduced root and both listeners. External and live-verified.
- [55PUS8108/12 field report](research/41-tpn236e-55pus8108-2026-11-21.md):
  passive SERV.U boot output, repeatable fixed-command access, an owner-built
  ARM probe, browser playback, USB diagnostics, measured eMMC backup coverage,
  a stored board-family template and ARM VM loader results.
- [NFSB mount-path verifier](research/40-nfsb-mount-check-2026-11-20.md):
  the patched verifier accepts a modified loop copy through the runtime check;
  the full dm mapping is verified in
  [43](research/43-nfsb-dm-mapping-2026-11-22.md).
- [ndp_led PWM backlight](research/39-ndp-led-pwm-backlight-2026-11-20.md):
  channel 0 duty dimmed and restored through the exported PWM functions.
- [Runtime verifier patch](research/38-runtime-verifier-patch-2026-11-20.md):
  the carrier patches `nfsb_verify` and accepts a modified signature; reboot
  restores the original. The full NFSB dm mapping is verified in
  [43](research/43-nfsb-dm-mapping-2026-11-22.md).
- [Level 3.5 reusable kernel carrier](research/37-kernel-carrier-level-3-5.md):
  KCFI-aware build/control tooling for runtime kernel read/write and calls,
  verified on the lab, including the direct verifier patch.
- [169.001 artifact verification and static follow-up](research/35-tpn236e-169001-static-2026-11-15.md):
  package hashes, 19/19 stored MD5s, verified offsets, and the 2023 boot chain.
- [43PUS7608/12 field scan](research/34-tpn236e-43pus7608-2026-11-14.md):
  port surface, no default CDP, no network entry.
- [169.001 corrections](research/36-tpn236e-169001-corrections-2026-11-16.md):
  `cmd_daemon` active, `msg_server` runtime domain, serial/USB-gated physical paths.
- [70PUS8108/60 network surface](research/33-tpn236e-70pus8108-network-surface-2026-11-14.md):
  JointSpace 6.1 and the unauthenticated `1926` surface.
- [Deep jailbreak roadmap](research/25-deep-jailbreak-roadmap.md):
  Level 3 verified, Level 3.5 complete, Level 4 boot chain mapped; the A/B
  switch to slot 0 is TESTED-NEGATIVE; the old slot 1 is licensed; the recovery
  is the p9/`EXT_CSD`.

## FreeTitan and the toolkit

The toolkit and [FreeTitan](https://github.com/abbguslof/freetitan) are sister
projects from the same maintainer. The toolkit owns root, persistence,
recovery, firmware research, and the launcher building blocks: `titan-shell`,
WPE WebKit, `titan-render`, and OpenCDM. FreeTitan is the experimental product
layer: the local home, setup wizard, phone remote, Apple Home bridge, Home
Assistant and MQTT bridge, app catalog, and custom UI.

FreeTitan uses this toolkit's root path and static BusyBox and stays a separate
repo. Use FreeTitan for the experimental product layer, or use the toolkit's
[Make your own launcher](guides/custom-launcher.md) guide and the
[WPE WebKit Buildroot recipe](guides/wpe-webkit-buildroot.md) to build your own
page or launcher. Send FreeTitan Home, server, setup, and app reports to
FreeTitan. Keep root, persistence, recovery, and firmware reports here.

## Documentation

The [documentation index](research/index.md) lists all research notes, guides, and
reference pages. Use the search box for exact model numbers, firmware strings,
function names, and error text.

## Project

The toolkit is MIT-licensed. The [project status](project.md),
[changelog](https://github.com/abbguslof/philips-titanos-tools/blob/main/CHANGELOG.md), and [security policy](https://github.com/abbguslof/philips-titanos-tools/blob/main/SECURITY.md) are kept in the
repository. Contributions, questions, and field reports are welcome in
[GitHub Discussions](https://github.com/abbguslof/philips-titanos-tools/discussions)
and on [GitHub](https://github.com/abbguslof/philips-titanos-tools).
