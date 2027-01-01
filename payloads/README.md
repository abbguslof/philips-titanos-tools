# Payloads

| File | Purpose |
| :--- | :--- |
| `autoscript.autoroot.txt` | One-line autoscript staged by `tools/autoroot_usb.py`. |
| `autoroot.sh` | USB root payload: diagnostics, BusyBox, firewall, `telnetd` on `:2323`, `READY`. |
| `persist_root.sh` | Installs the persistence hook the live firmware reads: `customer_env.sh`, or `/swdl/telnet/telnetd` on later `TPN256E` firmware. |
| `nfsb_raw_mount.sh` | Read-only mount of the SquashFS inside an NFSB partition. Run on the TV as root. |
| `emmc_backup.sh` | Read-only full eMMC user-area and boot-area backup to a mounted USB filesystem. Run on the TV as root. |
| `autoscript.diag.txt` | Older, broader diagnostic autoscript from the v4 research runs. Not the canonical autoroot payload. |
| `autoscript.stateproof.txt` | One-line, non-resetting autoscript that appends boot state to `/media/sda1/proof.txt`. |
| `root_boot.opt-block.sh` | Block for the local-blocks section of `root_boot.sh`: tmpfs `/root`, `opt` PATH, firewall, and Dropbear start. `persist_root.sh` keeps it on a reinstall. |
| `carrier/carrier.c` | Level 3.5 sysfs mailbox payload; merged into the vendor `ndp_logo.ko` by `tools/build_carrier.py`. |
| `carrier/carrier_raw.c` | Unchecked call helper for the carrier; compiled without KCFI. |
| `browser_wrap.sh` | Chrome DevTools Protocol injector for `./bin/browser.out`. Pointed at by `WRAPPER=/mtd_rwarea/apdat/browser_wrap.sh` in `customer_env.sh`; wraps `./bin/browser.out` with `--remote-debugging-port=9222 --remote-debugging-address=0.0.0.0 --remote-allow-origins=*` so Chrome/Edge can inspect the launcher UI without the DevView/Partner-Portal PIN. See [docs/guides/chrome-devtools-without-devview.md](../docs/guides/chrome-devtools-without-devview.md). |
| `nbrowser_wrap.sh` | Chrome DevTools Protocol injector for the resident `nbrowser` launcher on 2023 `TPN236E` units. Pointed at by `WRAPPER="exec /bin/sh /mtd_rwarea/apdat/nbrowser_wrap.sh"` in `customer_env.sh`; wraps `nbrowser` with `--remote-debugging-port=7788` only (this build rejects `--remote-debugging-address`). See [doc 67](../docs/research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md). |
| `busybox-armhf` | Static ARM hard-float BusyBox 1.35.0 (Debian). GPLv2; see `THIRD_PARTY_NOTICES.md`. |
| `bootstrap/bootstrap.sh` | Legacy generic reverse-shell example. Not used by the verified root path. |

## Which one do I use?

- **Ephemeral root from a cold boot:** `tools/autoroot_usb.py` stages
  `autoscript.autoroot.txt` + `autoroot.sh` + `busybox-armhf`.
- **Persistence after root:** run `persist_root.sh` from the root shell.
- **Diagnostics:** `autoscript.diag.txt` is a historical superset; it is not
  staged by the current tool.
- **Read-only filesystem inspection:** run
  `nfsb_raw_mount.sh <partition> <mountpoint>` on the TV as root. The tool
  copies the partition from offset `0x1000` to `/tmp`, attaches the copy
  read-only, and mounts it with `squashfs`. It does not write the partition or
  make a modified image bootable.

## BusyBox

BusyBox resolves applets from `argv[0]`. The binary must be named `busybox`.
The USB payload copies it to `/tmp/busybox`; the persistent hook copies it to
`/tmp/persist/busybox` so a USB stick left in the TV cannot overwrite the
running persistent binary.

## Safety

The payloads do not flush the firewall, do not use `pkill`, and do not write to
the read-only rootfs. The persistent installer writes under
`/mtd_rwarea/apdat` and `/tmp`; on the `/swdl/telnet/telnetd` variant it also
writes that one wrapper under `/swdl`. The raw NFSB mount copies to `/tmp` and
mounts read-only; it does not write the source partition.
