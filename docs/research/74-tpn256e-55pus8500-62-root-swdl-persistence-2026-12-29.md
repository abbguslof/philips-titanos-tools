# 74 — `55PUS8500/62` (`TPN256E`, `V056.010.035.001`): USB root, `/swdl` persistence, and a boot-time ad block

Date: 2026-12-29
Target: Philips `55PUS8500/62` (Turkey), chassis `TPN256E`, firmware
`TPN256E_V056.010.035.001`
Source: field report in
[issue #40](https://github.com/abbguslof/philips-titanos-tools/issues/40)

Status: **REPORTED** on hardware by the unit's owner. The maintainer has not
reproduced it. The chassis comes from the firmware string; the service menu
was not opened.

## Target

| Field | Value |
| :--- | :--- |
| Model | Philips `55PUS8500/62` |
| Chassis | `TPN256E` (firmware string) |
| Firmware | `TPN256E_V056.010.035.001`, build date 2026-11-27 |
| Platform | Novatek `NT72690`, `ChipID:690`, `SWType:secure`, `upgrade_xboot:yes` |
| Package keyword | `PH_2K25_ALL_EU_NT72690` |
| Kernel | Linux `6.1.124-gd063554eebf5-ab6`, `aarch64`, SMP PREEMPT |
| SELinux | Enforcing (`/sys/fs/selinux/enforce` reads `1`) |
| Layout | `root=/dev/mmcblk0p19` (SquashFS, read-only), `/mtd_rwarea` = `apdat` 1.8 GB, `/swdl` 1.7 GB, eMMC 7,634,944 KiB |

The layout matches the `TPN256E` map already documented in
[doc 27](27-8450-portability.md) and [doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md).
The reporter lists the `55PUS8450/12` and the `50PUS7810/12` as related
reports. The `50PUS7810/12` in [doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md)
runs the same `V056.010.035.001` build.

## 1. USB autoroot

A stick built with `tools/autoroot_usb.py` gave a root shell on `:2323` about
38 s after power-on, on the first cold boot with the stick in the `sda` port:

```text
uid=0(root) gid=0(root) groups=0(root) context=system_u:system_r:initrc_t
```

This matches the `initrc_t` context recorded for the lab unit and for the
other `TPN256E` field units. Status: **REPORTED**.

## 2. Persistence through the `/swdl` hook

`payloads/persist_root.sh` picked the `swdl` variant on its own:

- `grep -n customer_env /mtd_apexe/board/run.sh` found no match, so this
  build does not source `customer_env.sh`. That agrees with
  [doc 24](24-swdl-telnet-persistence-2026-11-11.md) and the `50PUS7810/12`
  in [doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md).
- `run_custom_impl.sh` lines 133–134 reference `/swdl/telnet/telnetd`.
- After a cold boot with no stick, `:2323` was open. `root_boot.log` showed
  the start at uptime 2.16 s, the `telnetd` PID, and
  `SUCCESS: telnetd listening on :2323`. `root_boot.ready` was present.

| Artifact | Size or mode |
| :--- | :--- |
| `/swdl/telnet/telnetd` | `-rwxr-xr-x`, 224 bytes |
| `/mtd_rwarea/apdat/root_boot.sh` | `-rwxr-xr-x`, 3,301 bytes |
| `/mtd_rwarea/apdat/busybox` | `-rwxr-xr-x`, 1,284,688 bytes |

This is the USB-less `root_boot.log` that the `55PUS8450/12` logs in
[doc 24](24-swdl-telnet-persistence-2026-11-11.md) did not include. It moves
the `/swdl` hook from a single unit without logs to a second `TPN256E` unit
with a fresh-uptime log. Status stays **REPORTED**: no maintainer
reproduction.

## 3. Backup over `nc`

The reporter pulled a backup over the telnet shell with BusyBox `nc` before
they installed Dropbear. The set was the
`tools/bootchain_dump.py` item list, the full NFSB
and Boot sets, an `apdat` slice, and the `mmcblk0` user area
(7,818,182,656 bytes).

Hash the stream while it is in flight. Hashing `/dev/mmcblk0` on the TV after
the transfer gives a different digest, because the running system keeps
writing the data partitions. A concurrent hash matched the local file.

`/tmp` is a tmpfs of about 700 MiB, so `/tmp/f` has to be a FIFO, not a
file. Start the hash reader first:

```sh
busybox mkfifo /tmp/f
busybox sha256sum < /tmp/f > /tmp/f.sha256 &
dd if=/dev/mmcblk0 bs=1048576 | busybox tee /tmp/f | busybox nc <host> <port>
wait; cat /tmp/f.sha256; rm -f /tmp/f /tmp/f.sha256
```

The report wrote the pipeline without `mkfifo`; this note adds it. The
[recovery gate](../guides/recovery-gate.md#path-b-network-pull-to-the-workstation)
uses the same FIFO over SSH.

Two verified copies exist (workstation and stick). No boot-chain write was
made.

## 4. Boot-time ad and telemetry block

`root_boot.sh` installs a block list before the shell opens. It reads the
FreeTitan netblock domain list and turns each name into `iptables -m string`
rules:

- UDP and TCP 53: match the name in hex (DNS query).
- TCP 443: match the name in the TLS SNI.
- Target `REJECT`, for both `iptables` (v1.8.11, legacy) and `ip6tables`.

The boot installed 51 IPv4 and 51 IPv6 rules
(`iptables -S OUTPUT | grep -c titanos-block` returned 51 on each stack).

The reporter added three names for the December 2026 home-screen autoplay
video ads:

| Name | Note |
| :--- | :--- |
| `ads.titanos.tv` | CNAME to `cloudfront.net`. Only the DNS-name rule catches it. |
| `android-promo.titanos.tv` | Added for the same ads. |
| `philips-beacons.xumo.com` | Added for the same ads. |

Use `iptables -w 5` for every rule. Without it, 1 of 102 rules lost an
`xtables` lock race at boot. The repo's own payloads already pass `-w 5`
(see `payloads/root_boot.opt-block.sh`).

Scope and limits:

- The rule set blocks named hosts, not the `titanos.tv` zone. This respects
  the warning in [doc 11](11-network-telemetry.md) and
  [doc 47](47-titanos-control-field-reports-2026-11-22.md): blocking the whole
  zone removes the stock home search and the Browser keyboard.
- The FreeTitan netblock list and the `root_boot.sh` changes are the
  reporter's. This repo does not ship them, and the maintainer has not
  checked the three added names.
- The report does not say whether the autoplay ads stopped.

## 5. Not tested

- FreeTitan install.
- Dropbear key-only SSH.
- The WPE launcher.
- A boot-area restore test. No boot-chain write was made.

## 6. What this adds

| Question | Answer from this report |
| :--- | :--- |
| Does USB autoroot work on `V056.010.035.001`? | Yes, first try (**REPORTED**). |
| Does the `/swdl/telnet/telnetd` hook survive a USB-less cold boot on a second `TPN256E` unit? | Yes, with `root_boot.log` (**REPORTED**). |
| Does `customer_env.sh` work on this build? | No, it is not sourced. |
| Can a backup stream over `nc` before SSH exists? | Yes, if the hash is taken while the stream runs. |
| Is a hostname-level ad block possible from `root_boot.sh`? | Yes, with `iptables -w 5` and string matching (**REPORTED**). |

No new root path, no boot-chain write, and no recovery change.
