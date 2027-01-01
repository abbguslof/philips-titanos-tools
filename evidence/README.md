# Evidence Index

Curated, redacted proof runs. Raw captures and full device dumps are kept in the
private research archive. See [REDACTION.md](REDACTION.md) for what was removed.

## USB autorun

| Set | What it proves | Key files |
| :--- | :--- | :--- |
| [v1-ttyS0-diag](usb-autoroot/v1-ttyS0-diag/) | The autoscript runs as root and `/dev/ttyS0` exists. | `proof.txt` |
| [v2-pty-rx](usb-autoroot/v2-pty-rx/) | `ttyS0` RX stays 0; BusyBox argv[0] issue. | `d/diag.txt`, `d/getty.txt`, `d/telnetd.txt` |
| [v3-telnetd-listen](usb-autoroot/v3-telnetd-listen/) | `telnetd` listens on `:2323`; local connect works; RX still 0. | `d/net3.txt`, `d/tlocal.txt`, `d/rx_*` |
| [v4-shell-uid0](usb-autoroot/v4-shell-uid0/) | **First interactive `uid=0` proof** over TCP. | `d/tl4.txt`, `d/net4.txt` |
| [v5-umfg-partitions](usb-autoroot/v5-umfg-partitions/) | 32-byte `UMFG` slices at `0x1A0200` in p1/p2. | `p1-umfg-0x1a0200.bin`, `p2-umfg-0x1a0200.bin` |
| [v6-regression](usb-autoroot/v6-regression/) | The stick was missing `busybox-armhf`; script ran, `telnetd` did not. | `d/net4.txt` (empty), `d/tl4.txt` (refused) |
| [v7-autoroot-success](usb-autoroot/v7-autoroot-success/) | Full cold-boot success: `uid=0`, `:2323`, `READY`. | `autoroot.log`, `autoroot-diag.txt`, `READY` |
| [v8-stateproof](usb-autoroot/v8-stateproof/) | Non-resetting autoscript writes one boot block per cold boot. | `proof.txt`, `run-meta.txt` |

## External firmware variant

| Set | What it proves |
| :--- | :--- |
| [tpn236e-55pus8108](tpn236e-55pus8108/) | Passive SERV.U boot output, browser playback, USB diagnostics, fixed-command and native process observations, eMMC backup coverage, live process contexts, library identities and Wayland output metadata, the 81x8 schematic reference, a stored board-name template and ARM VM loader observations for `55PUS8108/12` (`TPN236E_V236.006.169.001`). |
| [tpn256e-variant](tpn256e-variant/) | External USB autoroot on `55PUS8450/12`; it does not prove the `/swdl` hook after a USB-less boot. |

The [43PUS7608/12 root chain](../docs/research/42-tpn236e-43pus7608-rpc-injection-root-2026-11-21.md)
is a live external report with byte-checked anchors. No raw capture or payload
was supplied; the research note keeps the observations **REPORTED** and omits a
ready-to-run payload.

An additional [77OLED760/12 (TPN258E) report](tpn258e-77oled760/) includes
USB autoroot, a USB-less cold boot using the `/swdl` persistence hook, and
SSH after a subsequent USB-less cold boot (documented key-only setup; the
excerpt shows the session, not the auth method). Status: **REPORTED**
(external hardware test).

A [70PUS8108/60 (TPN236E) field report](../docs/research/33-tpn236e-70pus8108-network-surface-2026-11-14.md)
records read-only port and JointSpace 6.1 probes. The same-day follow-up
corrected the POST `503` result to a `curl --digest` bodyless-probe artifact and
recorded an unauthenticated `1926` control surface. No raw capture was supplied;
the research note keeps the observations **REPORTED** and does not treat the
closed ports or the auth gap as family facts.

## Hardware and firmware

| Set | What it proves |
| :--- | :--- |
| [hardware/xboot-serial.log](hardware/xboot-serial.log) | XBoot -> ATF -> EL1, `uart mode:0`, boot timing. |
| [firmware/upgrade_loader.html](firmware/upgrade_loader.html) | The historical Google Drive mirror returned a virus-scan warning page, not a loader. |

## Deep boot chain

| Set | What it proves |
| :--- | :--- |
| [deep/2026-11-12](deep/2026-11-12-8000-bootchain.md) | Read-only 8000 boot map: protected A/B secure slots; plain `p21` `kerupm` upgrade kernel; `p1/p2` UMFG slots; `p9` slot map; package-to-live matches and update environment. |
| [deep/2026-11-14](deep/2026-11-14-emmc-backup.md) | Full eMMC user-area and boot-area backup, plus a same-byte restore test on both boot areas. Sizes and hashes only. |
| [deep/2026-11-14 update path](deep/2026-11-14-update-path.md) | Component offsets and hashes, `nvt_eburner` function addresses and MD5-only checks, live slot matches, and the prepared dump-only package hashes. |
| [deep/2026-11-14 app-layer gate](deep/2026-11-14-app-update-gate.md) | USB trigger, `/swdl/autorun.upg` VER40 header, `libapp`/`libmid`/`libfwup` hashes and symbol addresses, RSA public-key verifier, and no private key. |
| [deep/2026-12-14 replacement board root](deep/2026-12-14-replacement-root.md) | The replacement board booted the USB autoroot stick, the full user area and boot areas were backed up read-only, and persistent root returned after a USB-less cold boot. Boot chain stock. |
| [deep/2026-12-14 replacement board baseline](deep/2026-12-14-replacement-baseline.md) | Read-only inventory, Dropbear SSH, kernel carrier, backlight, runtime NFSB raw mount, NAM `generic` shortcut launch, and browser VP9 playback on the replacement board. |
| [deep/2026-12-14 native video runtime](deep/2026-12-14-native-video-runtime.md) | VP9 OMX decode through `omx_nvt_video_dec`, `HDR0` caps metadata forwarded as SDP colour events, and `rect-clip` geometry readback on the replacement board. |

Raw partitions and NVM remain under `dist/` and are not published. See
[boot image map](../docs/research/28-boot-image-map.md) and [update package map](../docs/research/29-update-package-map.md).

## Runtime NFSB

| Set | What it proves |
| :--- | :--- |
| [runtime-nfsb](runtime-nfsb/) | A pristine NFSB mount verifies the header and creates verity targets; a modified block fails verity on read; the inner SquashFS at offset `0x1000` mounts directly with `squashfs`. |

The method and limits are in
[runtime NFSB bypass](../docs/research/17-runtime-nfsb-squashfs.md).

## Persistence

The persistent `customer_env.sh` hook was verified on hardware: after installing
it, removing the USB, and cold booting, the `:2323` root shell returned. The
redacted capture is [persistence/output.txt](persistence/output.txt): `uid=0`,
`system_u:system_r:initrc_t`, `telnetd pid 1500`, `READY`, listener on `:2323`,
and the explicit `:2323` ACCEPT rule. See
[persistence/README.md](persistence/README.md) for the procedure.

## Install and SSH

| Set | What it proves |
| :--- | :--- |
| [install/proof-1.txt](install/proof-1.txt) | A static `lsblk` runs from `/mtd_rwarea/apdat/opt/bin`. |
| [install/proof-2.txt](install/proof-2.txt) | The prefix and `PATH` survive a USB-less cold boot. |
| [install/ssh-build.txt](install/ssh-build.txt) | Static aarch64 Dropbear build provenance. |
| [install/ssh-live.txt](install/ssh-live.txt) | Key-only SSH, `PATH`, and the three failures and fixes. |
| [install/ssh-boot.txt](install/ssh-boot.txt) | SSH works after a USB-less cold boot. |

## Live inventory

| Set | What it proves |
| :--- | :--- |
| [live-inventory/phase-a-2026-11-09.txt](live-inventory/phase-a-2026-11-09.txt) | Redacted boot, SELinux, mount, device, and tooling census. |

## Evidence rules

- One claim per set; keep the smallest file that proves it.
- Redact serials, MACs, SSIDs, IPs, PINs, and credentials.
- Keep full partition dumps and raw pcaps out of the public tree.
- Update this index when adding or removing a set.
