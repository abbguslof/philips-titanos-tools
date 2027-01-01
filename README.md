<div align="center">
  <img src="assets/banner.svg" alt="Philips Titan OS Toolkit" width="100%" />

  <h1>Philips Titan OS Toolkit</h1>

  <p><strong>Root, inspect, and restore your own Philips TV.</strong></p>

  <p>A practical jailbreak, reverse-engineering, and local-control toolkit for Philips TVs running Titan OS on the Novatek NT72690 platform.</p>

  [![CI](https://github.com/abbguslof/philips-titanos-tools/actions/workflows/ci.yml/badge.svg)](https://github.com/abbguslof/philips-titanos-tools/actions/workflows/ci.yml)
  [![Docs](https://img.shields.io/badge/docs-GitHub%20Pages-blue.svg)](https://abbguslof.github.io/philips-titanos-tools/)
  [![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
  [![Tests](https://img.shields.io/badge/tests-130-brightgreen.svg)](tests/)
  [![Tested on](https://img.shields.io/badge/tested%20on-55PUS8000%2F12%20%C2%B7%20TPA256E-orange.svg)](docs/research/01-boot-chain-xboot-atf.md)
  [![SoC](https://img.shields.io/badge/SoC-Novatek%20NT72690-red.svg)](docs/research/01-boot-chain-xboot-atf.md)
  [![Help wanted](https://img.shields.io/badge/help%20wanted-other%20models-blue.svg)](https://github.com/abbguslof/philips-titanos-tools/issues)
  [![Sister project](https://img.shields.io/badge/sister%20project-FreeTitan-3a7d44.svg)](https://github.com/abbguslof/freetitan)
</div>

> **Scope.** This repo is for TVs you own. Every root path needs physical USB access: a cold boot for the tested lab, or a flag file and one warm reboot on a reported 2023 `TPN236E` unit. It is not a remote exploit, a firmware mirror, or a custom OS. Read [SECURITY.md](SECURITY.md) before you start.

## Start here

| I want to... | Go to |
| :--- | :--- |
| Get a root shell from a cold boot | [USB autoroot](docs/guides/usb-autoroot.md) |
| Keep root after a reboot | [Persistent root](docs/guides/persistent-root.md) |
| Make a web page the TV's home screen | [Make your own launcher](docs/guides/custom-launcher.md) |
| Install FreeTitan for a local home and phone remote | [FreeTitan](https://github.com/abbguslof/freetitan) |
| Inspect or extract firmware | [Firmware extraction](docs/guides/firmware-extraction.md) |
| Remove root and return to stock | [Restore to stock](docs/guides/restore-to-stock.md) |
| See what is proven and what is dead | [Verified findings and dead ends](docs/research/12-verified-findings-and-dead-ends.md) |
| See the current verified state and next gate | [STATE.md](STATE.md) |
| Back up the eMMC before boot-chain work | [Recovery gate](docs/guides/recovery-gate.md) |
| Plan the deepest jailbreak | [Deep jailbreak roadmap](docs/research/25-deep-jailbreak-roadmap.md) |
| Check whether my model is supported | [Model support](#model-support) |
| Read common questions | [FAQ](docs/guides/faq.md) |
| Browse the searchable docs | [GitHub Pages](https://abbguslof.github.io/philips-titanos-tools/) |
| Ask a question or share a model | [Discussions](https://github.com/abbguslof/philips-titanos-tools/discussions) |
| See release notes | [CHANGELOG.md](CHANGELOG.md) |

## What this is

This is a right-to-repair and reverse-engineering project for Philips TVs running Titan OS on the Novatek **NT72690** platform. It covers the full path from a USB stick to a live root shell, plus the firmware, NVM, channel-map, JointSpace, and Ambilight research behind it.

It is built for owners, repair techs, and reverse engineers who want to inspect or modify a television they control.

| Detail | Value |
| :--- | :--- |
| Tested model | `55PUS8000/12`, chassis `TPA256E` / `TPN256E` (service manual `SPN25.6E LA`), mainboard `715GD542` / `TPD.NT72690.PC762 (T)` |
| Tested firmware | `TPN256E_V056.010.032.001` (lab since the December 2026 network update; earlier `TPA256E_V056.002.236.191`) |
| Other models | See [Model support](#model-support). External reports have different limits. |
| Platform | Novatek `NT72690TBG-8C/S`, Linux 6.1.124, ARM64 kernel with `armv7l` userspace |
| Root path | USB autoroot at boot, physical access required |
| Persistence | `/swdl/telnet/telnetd` on the lab's `032` build and later `TPN256E` firmware; `customer_env.sh` on older builds. Check the live hook first. |
| Restore | Remove the USB stick, or delete the selected persistence hook and cold boot |

| This repo is | This repo is not |
| :--- | :--- |
| A reproducible research repo for a TV you own: firmware parsing, boot-chain notes, NVM/channel-map tooling, a USB root path verified on `55PUS8000/12`, and a persistent root hook. | A remote exploit, a cloud bypass for third-party devices, or a vendor firmware mirror. |
| A local-control toolkit: JointSpace, Ambilight `expert` mode, SAM export/import, and the `:2323` root shell. | A custom OS. The experimental product layer lives in [FreeTitan](https://github.com/abbguslof/freetitan). |
| A WPE WebKit launcher harness: `titan-render`, a page backend, OpenCDM over the stock Widevine CDM, and example home pages. | A finished launcher product. The toolkit provides the building blocks; [FreeTitan](https://github.com/abbguslof/freetitan) is the experimental product layer with the local home, remote, setup, and smart home bridges. |
| A physical-access path: USB stick + cold boot, with a documented restore. | A no-risk modification. Read the safety and restore notes first. |

## Model support

I own and test on the Philips **55PUS8000/12** (`TPA256E` / `TPN256E`). The toolkit targets Titan OS on the Novatek NT72690 platform. Other models share some hooks and partitions, but firmware details and status differ.

External reports are read-only and not maintainer-reproduced. Do not copy the 8000 bootchain or kernel carrier to a field unit.

| Model | Chassis | Firmware | Status | Report |
| :--- | :--- | :--- | :--- | :--- |
| **55PUS8000/12** | `TPA256E` / `TPN256E` | `TPN256E_V056.010.032.001` (earlier `236.191`) | **VERIFIED (lab)** | [USB root](docs/guides/usb-autoroot.md), [persistence](docs/guides/persistent-root.md), [kernel carrier](docs/research/37-kernel-carrier-level-3-5.md), [backlight](docs/research/39-ndp-led-pwm-backlight-2026-11-20.md), [NFSB verifier](docs/research/40-nfsb-mount-check-2026-11-20.md), [NFSB dm mapping](docs/research/43-nfsb-dm-mapping-2026-11-22.md), [service manual](docs/research/71-spn256e-service-manual-2026-12-22.md) |
| 55PUS8450/12 | `TPN256E` | `TPN256E_V056.010.032.001` | **REPORTED** | [USB root evidence](evidence/tpn256e-variant/), [portability](docs/research/27-8450-portability.md); `/swdl` persistence is reported here and verified on the lab `55PUS8000/12` on the same firmware |
| 55PUS8500/62 | `TPN256E` | `TPN256E_V056.010.035.001` | **REPORTED** | [field report](docs/research/74-tpn256e-55pus8500-62-root-swdl-persistence-2026-12-29.md); USB autoroot, `/swdl/telnet/telnetd` persistence with a USB-less `root_boot.log`, `customer_env.sh` not sourced; recovery and Dropbear untested |
| 50PUS7810/12 | `TPN256E` | `TPN256E_V056.010.026.001` | **REPORTED** | [field report](docs/research/50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md), [CDP guide](docs/guides/chrome-devtools-without-devview.md); USB autoroot and `customer_env.sh` persistence work; `/swdl/telnet/telnetd` hook absent; CDP shim without the DevView PIN; `boot0 == boot1`; notes 51–70 cover DevView, permissive v33, UART, SSH, Cactarium, firmware integrity, OTA persistence (035 is a full rebuild of 032), the live raw eMMC dump on 035, key handling (TEE vs normal-world), [libfwup signature-verify](docs/research/64-libfwup-signature-verify-bypass-035-2026-12-14.md) (static analysis, untested), the [appmgr SHORTCUT null-deref workaround](docs/research/65-appmgr-shortcut-null-deref-stop-workaround-2026-12-18.md), the [appmgr debug CLI unlock](docs/research/66-appmgr-debug-cli-unlock-stdin-eof-2026-12-18.md), [WPE WebKit 2.42.5 bring-up](docs/research/70-wpe-webkit-m3-bringup-and-activity-state-bits-2026-12-21.md), the [OpenCDM Widevine shim](docs/research/68-opencdm-thunder-shim-widevine-ce-cdm-2026-12-21.md), [Panfrost option research](docs/research/69-panfrost-option-research-2026-12-21.md), and the [TPN25.6E service manual](docs/research/72-tpn256e-service-manual-2026-12-22.md) |
| 77OLED760/12 | `TPN258E` | `058.010.032.001` | **REPORTED** | [compatibility report](evidence/tpn258e-77oled760/); USB root, `/swdl`, SSH; recovery and update untested |
| 55PUS9050/12 | `TPN258E` | `TPN258E_V058.010.032.001` | **REPORTED** | [field report](https://github.com/abbguslof/philips-titanos-tools/issues/18); USB autoroot, `uid=0`, SELinux Enforcing; key-only Dropbear SSH; JointSpace v6 pairing/remote, direct app launch TESTED-NEGATIVE; Apps key opens AppManager `generic` with a local backend; hardware VP9 video decode via OMX/MFC reported, Opus not established; device-tree `NT72676`; RAM-only after USB removal, no `/swdl` persistence; cold-boot persistence, deep standby, downgrade and full eMMC recovery open. Notes [60](docs/research/60-nam-generic-shortcut-local-launch-2026-12-14.md) and [61](docs/research/61-novatek-native-video-hdr-rect-clip-2026-12-14.md) record the NAM `generic` launch ABI and native HDR/rect-clip findings with static matches on the lab firmware |
| 55PML9019/12 | `TPN248E` | `248.010.000.121` | **REPORTED (control)** | [Titan OS control report](docs/research/47-titanos-control-field-reports-2026-11-22.md); JointSpace 6.1, Titan OS MQTT, DIAL, Nagra DRM; root untested |
| 77OLED759/12 | not reported | not reported | **REPORTED (control)** | [Titan OS control report](docs/research/47-titanos-control-field-reports-2026-11-22.md); JointSpace 6.1.0, Digest pairing, keys; root untested |
| 70PUS8108/60 | `TPN236E` | `TPN236E_V236.004.269.01` | **REPORTED** | [network surface](docs/research/33-tpn236e-70pus8108-network-surface-2026-11-14.md); no root; `1926` auth gap; `:7788` closed; [TPN23.6E service manuals](docs/research/73-tpn236e-service-manuals-2026-12-23.md) |
| 43PUS7608/12 | `TPN236E` | `236.006.169.001` | **REPORTED (root)** | [field scan](docs/research/34-tpn236e-43pus7608-2026-11-14.md), [169.001 artifact](docs/research/35-tpn236e-169001-static-2026-11-15.md), [corrections](docs/research/36-tpn236e-169001-corrections-2026-11-16.md), [RPC-injection root](docs/research/42-tpn236e-43pus7608-rpc-injection-root-2026-11-21.md), [stick-free `nbrowser` CDP](docs/research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md), [TPN23.6E service manuals](docs/research/73-tpn236e-service-manuals-2026-12-23.md); physical USB flag -> CDP -> `idtv` injection -> root; stick-free persistence validated; `WRAPPER` shim gives stick-free CDP on the resident `nbrowser` after root; no remote entry |
| 55PUS8108/12 | `TPN236E` | `236.006.169.001` | **REPORTED** | [FZ1A field report](docs/research/41-tpn236e-55pus8108-2026-11-21.md), [TPN23.6E service manuals](docs/research/73-tpn236e-service-manuals-2026-12-23.md); fixed UID 0 command in two boots; native ARM probe ran; interactive access and restore open |
| 50PUS8909/12 | `TPN248E` | `TPN248E_V248.010.000.121` | **REPORTED / OPEN** | [field report](https://github.com/abbguslof/philips-titanos-tools/issues/10); JointSpace 6.1; USB autoroot failed; offline `ttyS0` getty and empty root password; 2026 build untested |
| 55PQS8501/12 | `TPN266E` | `TV_NT72690E_2026_4K/066.002.126.131` | **REPORTED** | [SELinux exec-transition note](docs/research/49-nt72690e-2026-selinux-exec-transition-2026-11-24.md); USB autoroot and `/swdl/telnet/telnetd` persistence both worked unmodified; new `NT72690E` 2026 platform generation, cloud-first `idtv`, local UI override path does not apply; `chcon`+exec crosses an SELinux domain the root shell can't `runcon` into, but display-layer takeover is still unsolved |

If your model is missing, open a [field report](https://github.com/abbguslof/philips-titanos-tools/issues/new/choose) with the model, chassis, firmware, and what worked or failed.

## How it works

```mermaid
flowchart LR
    USB["USB autoroot stick"] --> MENU["quick_debug/menu auto"]
    MENU --> ROOT["uid=0 root shell on :2323"]
    ROOT --> PERSIST["persist_root.sh"]
    PERSIST --> HOOK{"Which firmware hook?"}
    HOOK -->|customer_env.sh| ENV["apdat hook"]
    HOOK -->|/swdl/telnet/telnetd| SWDL["/swdl wrapper"]
    ENV --> COLD["Cold boot, USB removed"]
    SWDL --> COLD
    COLD --> BACK["Root shell plus optional SSH"]
```

The TV evaluates a script from `/media/sda1` as root during boot. The USB tool builds that stick. The persistence installer then finds the hook the live firmware reads and starts the same delayed `root_boot.sh` after the boot firewall.

## Quick start

You need a spare USB stick, physical access to the TV, and a Linux host with `sfdisk`, `mkfs.fat`, `fatlabel`, `lsblk`, and `mount`. The stick is reformatted.

### 1. Build the USB root stick

```bash
git clone https://github.com/abbguslof/philips-titanos-tools.git
cd philips-titanos-tools
sudo ./tools/autoroot_usb.py --device /dev/sdX --host 192.0.2.10
```

Replace `/dev/sdX` with the **whole USB disk**, not a partition. Replace `192.0.2.10` with your TV's LAN address. The tool creates an MBR/FAT32 stick with an empty label, stages the payload, and verifies the files.

### 2. Cold boot and connect

1. Unplug the TV from AC and wait 10 seconds.
2. Insert the stick into the USB port that enumerates as `sda` on the TV.
3. Plug the TV back in. `quick_debug/menu auto` waits 30 seconds before it evaluates the script, so wait at least 45 seconds.
4. Connect with a raw client and run `id`:

```bash
nc <TV_IP> 2323
# or: socat -,raw,echo=0 tcp:<TV_IP>:2323
id
```

Expected: `uid=0(root) ... context=system_u:system_r:initrc_t`.

### 3. Keep root after reboot

From the root shell, serve the repo on your workstation and run the installer:

```sh
# Workstation:
#   python3 -m http.server 8000 --bind 0.0.0.0

# TV:
/tmp/busybox wget -O /tmp/persist_root.sh http://<WORKSTATION_IP>:8000/payloads/persist_root.sh
/bin/sh /tmp/persist_root.sh
```

The installer detects which hook the firmware reads. On the tested `55PUS8000/12` it uses `customer_env.sh`. On later firmware that dropped that hook, it writes the `/swdl/telnet/telnetd` wrapper. Remove the USB stick, cold boot, and reconnect.

See [persistent root](docs/guides/persistent-root.md) for the full test and recovery procedure.

## Verified on hardware

Hardware checks below ran on the `55PUS8000/12` unless a row names another unit.

Status labels: **Verified** means reproduced on a tested TV or checked against the shipped artifact. **Reported** means an external contributor tested it on hardware and named the unit and firmware. **Dead** means the path failed on this build.

### Root and persistence

| Capability | Status | Evidence |
| :--- | :--- | :--- |
| Interactive `uid=0` shell over TCP `:2323` from a cold boot with a USB stick | **Verified** | [v4](evidence/usb-autoroot/v4-shell-uid0/), [v7](evidence/usb-autoroot/v7-autoroot-success/) |
| Root shell survives reboot without the USB stick (`customer_env.sh` hook) | **Verified** | [persistence evidence](evidence/persistence/output.txt) |
| Root shell survives reboot on a later `TPN256E` firmware with the `/swdl/telnet/telnetd` seam | **Reported** | [variant note](docs/research/24-swdl-telnet-persistence-2026-11-11.md) |
| Static tools on `/mtd_rwarea/apdat/opt` and key-only Dropbear SSH on `:2222` across a USB-less boot | **Verified** | [install prefix](docs/research/21-install-prefix-2026-11-10.md), [persistence](docs/research/22-opt-prefix-persistence-2026-11-10.md), [SSH](docs/research/23-dropbear-ssh-2026-11-10.md) |
| USB autorun stick builder with MBR/FAT32, empty label, and SHA-256 verification | **Verified** | [`tools/autoroot_usb.py`](tools/autoroot_usb.py) |

### Recovery

| Capability | Status | Evidence |
| :--- | :--- | :--- |
| Read-only full eMMC and boot-area backup | **Verified** | [2026-11-14 backup](evidence/deep/2026-11-14-emmc-backup.md) |
| Restore from backup (same bytes, both boot areas) | **Verified** | [2026-11-14 backup](evidence/deep/2026-11-14-emmc-backup.md) |
| Corrupted-image restore | **Not tested** | [Recovery gate](docs/guides/recovery-gate.md) |
| eMMC `UE1` location, supply rails, and pinout | **UE1 and `1V8_EMMC`/`3V3_EMMC` confirmed; pinout open** | [service manual note](docs/research/71-spn256e-service-manual-2026-12-22.md) |

### Research and local control

| Capability | Status | Evidence |
| :--- | :--- | :--- |
| Firmware container parsing (`TIMG` / `TIMGPKGVER40` / `PIMG` / `NFSB` / SquashFS LZO) | **Verified statically** | [firmware guide](docs/guides/firmware-extraction.md) |
| Update-package component map and MD5-only burner checks | **Verified (local package)** | [Update path](docs/research/30-update-path-2026-11-14.md) |
| App-layer USB update trigger and RSA gate | **Verified on hardware: genuine VER40 update wrote slot 0; the live boot stayed slot 1/boot1 (`lnikauth pass`); slot 0 is not licensed** | [App-layer gate](docs/research/31-app-update-gate-2026-11-14.md), [A/B failure](docs/research/48-ab-switch-failure-2026-11-22.md) |
| NDAL V4L2 AC-on reset trigger (`/dev/video24`) | **Verified statically; eburner entry open** | [NDAL V4L2](docs/research/32-ndal-v4l2-reset-2026-11-14.md) |
| U-Boot-style NVM environment read/write with dual CRC32 | **Verified** | [NVM reference](docs/reference/file-formats.md#u-boot-nvm-nvm_ubootdatdata) |
| Runtime raw SquashFS mount inside an NFSB image (read-only) | **Verified** | [runtime NFSB](docs/research/17-runtime-nfsb-squashfs.md), [evidence](evidence/runtime-nfsb/) |
| Runtime NFSB `linear` + `verity` dm mapping on a loop copy (read-only) | **Verified** | [NFSB dm mapping](docs/research/43-nfsb-dm-mapping-2026-11-22.md) |
| Modified NFSB data block passing dm-verity after a rebuilt tree and header digest | **Verified** | [dm-verity data path](docs/research/44-nfsb-verity-data-path-2026-11-22.md) |
| Host-built SquashFS + NFSB header/tree mounted read-only on a loop copy | **Verified** | [Custom NFSB mount](docs/research/45-custom-nfsb-mount-2026-11-22.md) |
| Level 4 boot-chain map (read-only): A/B pair, static VTBL/NVHC/U-Boot, encrypted XBoot, component trailers, eMMC boot-part switch | **Verified (read-only)** | [Level 4 map](docs/research/46-level4-boot-chain-map-2026-11-22.md) |
| A/B switch to the update slot 0 | **Tested negative: `lnikauth` fails; the old slot 1/boot1 is the licensed pair; recovery p9 DBFG 2 + `EXT_CSD 0x50`** | [A/B failure](docs/research/48-ab-switch-failure-2026-11-22.md) |
| JointSpace local control (keys, volume, input, Ambilight `expert` mode) | **Verified** | [JointSpace research](docs/research/08-jointspace-api.md) |
| Opera/Chromium DevTools on TCP `:7788` | **Open on the LAN** | [webview research](docs/research/13-webview-launcher-ipc.md#chromium-devtools-on-7788) |
| Stick-free CDP on the resident `nbrowser` (2023 `TPN236E`) | **Reported** | [doc 67](docs/research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md), [`nbrowser_wrap.sh`](payloads/nbrowser_wrap.sh) |
| WPE WebKit launcher page with hardware video and Widevine (50PUS7810/12) | **Reported** | [launcher guide](docs/guides/custom-launcher.md), [note 70](docs/research/70-wpe-webkit-m3-bringup-and-activity-state-bits-2026-12-21.md), [note 68](docs/research/68-opencdm-thunder-shim-widevine-ce-cdm-2026-12-21.md), [`example launcher`](tools/titan-shell/launcher/README.md) |
| Serial `SERV.U` interactive shell | **Dead** (`ttyS0` TX only; RX received nothing) | [hardware notes](docs/research/07-hardware-serv-u.md) |
| JointSpace engineering routes (`/6/debug`, `/6/devtools`, ...) | **Dead** (`tvtype: consumer`) | [dead ends](docs/research/12-verified-findings-and-dead-ends.md) |

The full story, including the paths that failed, is in [verified findings and dead ends](docs/research/12-verified-findings-and-dead-ends.md).

## What root unlocks

Once you have `uid=0`, you can inspect the live system, back up and verify NVM/EDID/channel data, parse the firmware container, control the TV over JointSpace, drive Ambilight LEDs, and run your own service after a cold boot.

| Root capability | Why it matters |
| :--- | :--- |
| Live shell on `:2323` | Inspect mounts, processes, partitions, `ttyS0`, SELinux, and the UI stack. |
| NVM/EDID/channel backups | Recover from a bad service-menu or tuner experiment. |
| Firmware parsing | Understand `TIMG`/`PIMG`/`NFSB`/SquashFS before flashing anything. |
| JointSpace + Ambilight | Local keys, volume, input, per-LED RGB, and live color telemetry. |
| Persistent hook | Start your own userspace service after a cold boot, with a delete-to-restore path. |
| `/swdl` + `apdat` seams | Experiment with local UI, keyboard, or config without rootfs writes. |
| Read-only raw SquashFS mount | Inspect or reuse an NFSB image without the `nfsb` verifier. |

## Toolbox

| Tool | Use it for |
| :--- | :--- |
| `tools/autoroot_usb.py` | Build the USB root stick with verified payloads. |
| `payloads/persist_root.sh` | Install the persistence hook the live firmware reads. |
| `tools/uboot_nvm_tool.py` | Inspect, verify, edit, and recalculate NVM dual CRC32. |
| `tools/edid_tool.py` | Inspect and verify SAM EDID data. |
| `tools/channel_map_tool.py` | Verify and rebuild `chanLst.bin` with CRC-16/MODBUS. |
| `tools/jointspace_client.py` | Discover the TV, pair, send keys, switch inputs, and control Ambilight. |
| `tools/ambilight_controller.py` | Drive per-LED colors and a local Ambilight web controller. |
| `tools/firmware/fetch.py` | Find firmware links for your own model. |
| `tools/firmware/parse_timg.py` | List, verify, and extract `TIMG`/`TIMGPKGVER40`/`PIMG` components. |
| `tools/probe/` | Static control-surface probes for `ntkmem`, GPIO, and input. |
| `tools/deep_probe.py` | Read-only deep inventory with redaction and a readiness summary for field reports; safe for the 8000 lab and field units. |
| `tools/bootchain_dump.py` | Read-only local pull of the 8000 boot areas and metadata partitions. |
| `tools/bootchain_inspect.py` | Local uImage/CRC/entropy inspection of the boot dumps. |
| `tools/boot_metadata.py` | Parses `PPCH`/`STBC`/`VTBL` and scans the `p9` boot metadata. |
| `tools/wpe-build/` | Buildroot recipes for WPE WebKit 2.42.5 and 2.52.6. |
| `tools/titan-shell/` | `titan-render`, hardware video sink, TV settings, and example launcher pages. |
| `tools/wpebackend-titan/` | Direct Wayland page backend, remote input, and Home hook. |
| `tools/opencdm-shim/` | OpenCDM C API over the stock Widevine CE CDM for WPE EME. |

## Documentation map

| Read this | Why |
| :--- | :--- |
| [Documentation index](docs/research/index.md) | Full index with status labels |
| [USB autorun hook](docs/research/05-usb-autorun-hook.md) | The exact boot-time eval chain |
| [Persistent root](docs/guides/persistent-root.md) | Vendor boot hook to `root_boot.sh`, including the `/swdl` variant |
| [Make your own launcher](docs/guides/custom-launcher.md) | Page messages, install steps, and rollback for `titan-render` |
| [WPE WebKit Buildroot recipe](docs/guides/wpe-webkit-buildroot.md) | Build the 2.42.5 runtime with GStreamer, EME, and TLS |
| [WPE WebKit 2.42.5 bring-up](docs/research/70-wpe-webkit-m3-bringup-and-activity-state-bits-2026-12-21.md) | First frame, libwpe activity-state bug, and gdb recipe |
| [Restore to stock](docs/guides/restore-to-stock.md) | Remove the USB path, the persistence hook, or restore NVM |
| [Boot chain: XBoot -> ATF -> Linux](docs/research/01-boot-chain-xboot-atf.md) | Why there is no interactive U-Boot |
| [Flash layout and partitions](docs/research/02-flash-layout-and-partitions.md) | The canonical p9/p11/p20/p31/p36 map |
| [Firmware container format](docs/research/03-firmware-container-timg-pimg-nfsb.md) | `TIMG`, `PIMG`, `NFSB`, MD5 vs RSA/SHA-256 |
| [Firmware acquisition](docs/guides/firmware-acquisition.md) | How to obtain the package for your own model |
| [Firmware extraction](docs/guides/firmware-extraction.md) | Parse and carve a package without hardcoded offsets |
| [JointSpace API](docs/research/08-jointspace-api.md) | Local control, pairing, Ambilight |
| [Service mode (SAM)](docs/research/09-service-mode-sam.md) | NVM/channel/EDID export-import |
| [Network telemetry](docs/research/11-network-telemetry.md) | Ad auctions, ACR, captive-portal pings |
| [Webview, launcher, and native IPC](docs/research/13-webview-launcher-ipc.md) | Chromium/Opera webview, OIPF, developer sequences, TLS pinning |
| [App framework and startup surface](docs/research/14-app-framework.md) | `nvt.app.ini`, `idtv`/`nbrowser`, local keyboard, `/swdl` overlay |
| [Runtime NFSB bypass](docs/research/17-runtime-nfsb-squashfs.md) | Mount the inner SquashFS read-only without the NFSB verifier |
| [Glossary](docs/reference/glossary.md) | Canonical terms, including the two different `boot0`s |

## Hardware evidence

Hardware claims link to redacted logs, hashes, or short captures under [`evidence/`](evidence/README.md). Terminal output stays copyable and searchable. The diagram above and the command blocks show the path without screenshots.

## Safety and legal

- **Owned devices only.** Do not use this on a TV you do not own or lack permission to modify.
- **Physical access required.** The root path is a boot-time USB autorun. It is not remote.
- **Warranty and brick risk.** The documented paths avoid flash writes, but you are responsible for your hardware.
- **Restore path.** Pull the USB and cold boot for the ephemeral path. Remove the selected persistence hook (`customer_env.sh` or `/swdl/telnet/telnetd`) for persistence. See [restore to stock](docs/guides/restore-to-stock.md).
- **The runtime raw mount is read-only.** It does not flash, re-sign, or boot a modified NFSB image. Do not write the boot partitions.
- **No vendor firmware in the repo.** The package is not redistributed. The acquisition guide explains how to obtain it for your own model and verify it.
- **No real device data.** Serials, MACs, SSIDs, PINs, pairing credentials, and raw captures are redacted or excluded. See [evidence/README.md](evidence/README.md).

This project is independent research and is not affiliated with or endorsed by Philips, TP Vision, Novatek, or WhaleTV. Trademarks remain the property of their owners. Original code and documentation are MIT licensed. Third-party components are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## FreeTitan and the toolkit

The toolkit and [FreeTitan](https://github.com/abbguslof/freetitan) are sister
projects from the same maintainer. The toolkit owns root, persistence,
recovery, firmware research, and the launcher building blocks: `titan-shell`,
WPE WebKit, `titan-render`, and OpenCDM. FreeTitan is the experimental product
layer: the local home, setup wizard, phone remote, Apple Home bridge, Home
Assistant and MQTT bridge, app catalog, and custom UI.

FreeTitan uses this toolkit's root path and static BusyBox and stays a separate
repo. Use FreeTitan for the experimental product layer, or use the toolkit's
[Make your own launcher](docs/guides/custom-launcher.md) guide and the
[WPE WebKit Buildroot recipe](docs/guides/wpe-webkit-buildroot.md) to build
your own page or launcher. Send FreeTitan Home, server, setup, and app
reports to FreeTitan. Keep root, persistence, recovery, and firmware reports
here.

## Tests

```bash
python3 -m pip install -r requirements.txt
python3 -m unittest discover tests
```

The suite covers the dual-CRC32 NVM format, CRC-16/MODBUS channel maps, EDID integrity, firmware container parsing (`TIMG` and `TIMGPKGVER40`), JointSpace helpers, USB staging, autoroot staging, the persistence installer, and the raw NFSB mount helper. Hardware-dependent steps are documented, not faked.

## Contributing and security

- [CONTRIBUTING.md](CONTRIBUTING.md) for dev setup, tests, redaction rules, and the PR checklist.
- [Discussions](https://github.com/abbguslof/philips-titanos-tools/discussions) for questions, model reports, and ideas.
- [SECURITY.md](SECURITY.md) for the threat model, disclosure, and what not to report publicly.
- [ACCESSIBILITY.md](ACCESSIBILITY.md) for the docs and Ambilight studio scope, known gaps, and reporting.
- [docs/adr](docs/adr/) for the architecture decisions behind the repo.

## Support

This is student-run, unfunded work. [GitHub Sponsors](https://github.com/sponsors/abbguslof) is optional and never required; it buys project time, not features or priority.

## Keywords

Philips Titan OS jailbreak, Titan OS root, Philips TV root, Philips TV SSH, Philips TV hacking, Titan OS hacking, TV jailbreak, TV root, Philips TV models, Titan OS models, 55PUS8000/12, 55PUS8450/12, 77OLED760/12, 55PML9019/12, 77OLED759/12, 70PUS8108/60, 43PUS7608/12, TPA256E, TPN256E, TPN236E, TPN258E, Novatek NT72690, USB autoroot, persistent root, XBoot, ATF, firmware extraction, TIMG, PIMG, NFSB, SquashFS, raw SquashFS mount, runtime NFSB bypass, U-Boot NVM, dual CRC32, SAM, Service Alignment Mode, channel maps, CRC-16/MODBUS, JointSpace, Ambilight, local control, right-to-repair, smart TV reverse engineering, owner-authorized hacking, firmware reverse engineering, telemetry audit, debloat.
