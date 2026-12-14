# USB networking kernel modules not shipped on `TPN256E_V056.010.026.001`

Status: **REPORTED (external) / OPEN.** The TV firmware ships a kernel built
with USB networking as a standalone subsystem (USB host is live; USB serial
and USB audio modules load and work), but **none of the USB-networking
driver modules are present on the filesystem**. A USB Ethernet adapter
plugged into a TV USB port enumerates on the USB bus but gets no network
interface: there is nothing for `modprobe` to find.

This note documents the gap so that anyone who holds the TPV / Novatek GPL
kernel source for build tag `6.1.124-gd063554eebf5-ab6 #4 2025-05-27` can
build the missing modules and share them.

Target:

| Field | Value |
| :--- | :--- |
| Model | Philips `50PUS7810/12` |
| Chassis | `TPN256E` |
| Firmware | `TPN256E_V056.010.026.001` (build `2026-07-01`) |
| Kernel | `6.1.124-gd063554eebf5-ab6 #4 SMP PREEMPT Tue May 27 11:36:10 CST 2025 aarch64` |
| Kernel SDK banner | `20260622-1dad722fdc1-sdk000.081MP20.PPR5.024` (from `cmdline`'s SDK tag; see doc 50 evidence) |
| Scope | Owner-authorized read-only inventory. |

## What's actually there

Vendor kernel modules on this firmware live under
`/mtd_apexe/board/modules/`, not `/lib/modules/$(uname -r)/`. The latter
directory **does not exist** on this unit. `lsmod` works; `modprobe` with no
modules.dep is a no-op; `insmod` with an explicit path works for a correctly
built `.ko`.

Shipped modules: see
[evidence/.../usb-networking-modules-absent.txt](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/tpn256e-50pus7810-v010026/usb-networking-modules-absent.txt).
In summary: WiFi (`88x2eu`, `8192fu`), Bluetooth (`rtk8822eu_btusb`,
`bluetooth`, `rfcomm`, `hidp`), USB audio (`snd_usb_audio`,
`snd_usbmidi_lib`), USB serial (`ftdi_sio`, `ch343`, `cp210x`, `usbserial`),
media / display (the `ndp_*` family), the built-in Ethernet MAC
(`ntkethmac`), the Mali GPU (`mali_kbase`), and TEE client (`kteeclient`).

**Missing** (searched the whole filesystem on the running unit):

| Module | In-tree path | Purpose |
| :--- | :--- | :--- |
| `usbnet.ko` | `drivers/net/usb/usbnet.c` | Shared framework for USB-to-Ethernet drivers. |
| `mii.ko` | `drivers/net/mii.c` | Media-Independent-Interface helpers used by most USB-Eth drivers. |
| `cdc_ether.ko` | `drivers/net/usb/cdc_ether.c` | Generic CDC Ethernet class driver (RNDIS/CDC-ECM). |
| `r8152.ko` | `drivers/net/usb/r8152.c` | Realtek RTL8152 / RTL8153 (USB 2.0 / 3.0 Gbit). |
| `asix.ko`, `ax88179_178a.ko` | `drivers/net/usb/` | ASIX AX887xx / AX881xx. |
| `lan78xx.ko` | `drivers/net/usb/lan78xx.c` | SMSC/Microchip LAN78xx. |

None appear in `lsmod`, under `/mtd_apexe/board/modules/`, under `/vendor`
(absent on this build), under `/system` (absent), or anywhere else the
`find` on the live filesystem can reach.

## What a plugged USB-Ethernet adapter does today

With an RTL8153-based adapter (`Lenovo ThinkPad USB LAN`, VID:PID
`17ef:7205`) inserted into either of the TV's two USB-A ports:

- `lsusb` on the TV would list the device (USB host is clearly live — WiFi,
  audio, serial dongles all work).
- `dmesg` shows the enumeration event.
- **No `eth1`, `usb0`, or similar interface appears** under
  `/sys/class/net/` (confirmed by this reporter). `ifconfig -a` output is
  unchanged from the no-dongle baseline: `lo`, `wlan0`, the built-in
  `eth0`/`ntkethmac`.

So the kernel driver interface is simply not in the running kernel's symbol
space, and there is no shipped `.ko` to load.

## What would need to happen

1. **Match the exact kernel build.** `uname -r` resolves to `6.1.124-gd063554eebf5-ab6`:
   - `6.1.124` is upstream stable;
   - `g-d063554eebf5` is a Git describe fragment (`g` prefix → git);
   - `-ab6` suggests Android-Build-6 — this firmware's kernel is derived
     from the Android Common Kernel 6.1 branch, as most Novatek NT72690
     Android-capable SoCs ship.
   - Build timestamp `Tue May 27 11:36:10 CST 2025` on host `oabuild59`.
2. **Obtain the GPL source drop for that tag.** Philips (TPV) has a public
   opensource mirror obligation under GPL. The Novatek SDK itself is
   proprietary; only the Linux kernel + any GPL userspace pieces are
   subject to the obligation.
3. **Reproduce `.config`.** If a kernel `.config` is embedded in the running
   image at `/proc/config.gz`, that is the exact config to use. If not, the
   SDK drop usually includes `defconfig` files per board.
4. **Enable the USB-net targets as modules.** They are almost always
   `tristate` in upstream:
   - `CONFIG_USB_USBNET=m`
   - `CONFIG_USB_NET_CDCETHER=m`
   - `CONFIG_USB_RTL8152=m`
   - `CONFIG_MII=m`
   Dependencies: `CONFIG_USB=y` (already true on this unit), `CONFIG_NET=y`
   (true), `CONFIG_INET=y` (true), `CONFIG_ETHERNET=y` (true).
5. **Build out-of-tree against the vendor source tree.** `make -C <src>
   M=$PWD CROSS_COMPILE=aarch64-linux-gnu- ARCH=arm64 modules`. Zig 0.17.1
   as `CC` with target `aarch64-linux-musl` is sufficient for the Dropbear
   build (doc 54) but kernel-module builds are stricter — mainline requires
   gcc or a recent clang tuned to the kernel's `KBUILD_CFLAGS`. The Android
   Common Kernel 6.1 build is tested with clang from the NDK.
6. **Verify module vermagic.** `.ko`'s vermagic string must match
   `6.1.124-gd063554eebf5-ab6 SMP preempt mod_unload aarch64`. If any
   character differs, `insmod` returns `exec format error`. This is the
   failure mode when the source tree is "close enough but not exact".
7. **Load at boot via a customer_env hook.** The persistence track (doc 06)
   already runs sh at the right moment to `insmod` a staged module. SELinux
   under the v33 permissive policy (doc 52) permits module load from
   `initrc_t`.

## Alternative paths

- **Realtek's out-of-tree r8152 release** (available on realtek.com). Still
  needs matching kernel headers; same vermagic constraint.
- **Switch adapter chipset** to one the TV might one day get a driver for.
  No in-tree USB-Ethernet driver is shipped on this unit, so changing
  adapter does not change the outcome without a module build.
- **Build time/space**: the TV filesystem has no C toolchain, kernel
  headers, or build-essential; this is strictly a cross-compile on a
  workstation.

## Why bother

The built-in Ethernet jack on this unit is **100 Mbit** (half of a USB 2.0
Ethernet dongle's realistic throughput). The LAN router is gigabit and the
WiFi link (dual-band 802.11ac) negotiates above the wired jack most of the
time on this unit. For streaming use (Netflix 4K ≤ 25 Mbit, Disney+ 4K
≤ 25 Mbit) the 100 Mbit jack is fine. The driver gap matters mainly for:

- **Reading large on-device artifacts** (partition dumps, catalogue fetches,
  module binaries copied back to the workstation) — 100 Mbit caps those at
  ~11 MB/s.
- **Research throughput** when iterating a build cycle that writes multiple
  hundred-megabyte files between TV and workstation.

## Handoff

If you have the TPV / Novatek GPL kernel drop that matches
`6.1.124-gd063554eebf5-ab6 ... #4 2025-05-27 oabuild59`, please share
whatever's safe to share (link, hash, or a one-line note). This is an open
TODO on this reporter's unit and probably on every TPN256E unit.
