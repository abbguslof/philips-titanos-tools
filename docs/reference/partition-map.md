# Partition map

Canonical numbers for the tested `55PUS8000/12`. `mmcblk0` is 7,634,944 KiB
with 40 user-area partitions. The two eMMC boot areas are separate devices.
The [`SPN25.6E LA` service manual](../research/71-spn256e-service-manual-2026-12-22.md)
lists the 8 GB eMMC as `UE1`. Other models may differ; confirm against your
own `/proc/partitions` and `/proc/mounts`.

| Device | Name / role | Access | Notes |
| :--- | :--- | :--- | :--- |
| `mmcblk0boot0` | eMMC boot area | block device | 4 MiB; XBoot image. |
| `mmcblk0boot1` | eMMC boot area | block device | 4 MiB; XBoot image. |
| `mmcblk0p1` | vendor `boot0` | raw | `UMFG` at `0x1A0200`, value `0` on the tested unit. |
| `mmcblk0p2` | vendor `boot1` | raw | `UMFG` at `0x1A0200`, value `1` on the tested unit. |
| `mmcblk0p3` | DDR config | raw | `DDRC` magic. |
| `mmcblk0p4` | DDR config | raw | `DDRC` magic. |
| `mmcblk0p7` | indexed data | raw | `PIDX` magic. |
| `mmcblk0p8` | indexed data | raw | `PIDX` magic. |
| `mmcblk0p9` | `misc` | raw | `DBFG`; partition tables and boot flags. The SAM NVM wrapper uses partition ID 9. |
| `mmcblk0p11` | `nvm_dat` | raw | Live raw NVM: `macaddr`, `uart_mode`, `mds_mode`, `bootdelay`. |
| `mmcblk0p13`–`p18` | U-Boot legacy images | raw | `27 05 19 56` magic. |
| `mmcblk0p19` | `NFSB` secure fs | mapped | Not rootfs. |
| `mmcblk0p20` | rootfs | squashfs ro | `/`; `root=/dev/mmcblk0p20`. |
| `mmcblk0p21` | U-Boot legacy image | raw | `27 05 19 56` magic. |
| `mmcblk0p31` | `apdat` | ext4 rw | `/mtd_rwarea`; `/mtd_apdat` symlink. |
| `mmcblk0p32`–`p35` | `NFSB` secure fs | mapped | Application/UI images. |
| `mmcblk0p36` | pstore | raw | `nvt_pstore_mmc.blkdev`. |

## Mounted named volumes

| Mount | Source | Access |
| :--- | :--- | :--- |
| `/` | `mmcblk0p20` | ro |
| `/mtd_apexe` | mapped `mtd_apexe` | ro |
| `/apexe_ext` | mapped `apexe_ext` | ro |
| `/chanfac` | `channel_fac` | ro |
| `/misctmp` | `misc_tmp` | rw |
| `/tkconfig` | `devcfg` | ro |
| `/devcfg_rw` | `devcfg_rw` | rw |
| `/frcfw` | `frc_fw` | ro |
| `/demo` | `demo` | rw |
| `/aqtbl` | `aq` | ro |
| `/pqtbl` | `pq` | ro |
| `/nvm_file` | `nvm_file` | rw |
| `/swdl` | `sw_dl` | rw; vendor update overlays and the `/swdl/telnet/telnetd` boot hook. |
| `/mtd_rwarea` | `apdat` | rw |
| `/mtd_tmpdat` | `tmpdat` | rw |

See [flash layout](../research/02-flash-layout-and-partitions.md) for the
evidence and the two-`boot0` warning.

## NVM location on the 55PUS8108/12

**VERIFIED offline** for the [55PUS8108/12 field unit](../research/41-tpn236e-55pus8108-2026-11-21.md)
on firmware `TPN236E_V236.006.169.001`. In its saved eMMC user area, both
GPT copies identify partition 9 as `nvm_dat` (1 MiB). The 55PUS8000/12
table above places `nvm_dat` at partition 11. When inspecting a backup,
look up the partition by name in that image's GPT.

### Which EDID blocks does the firmware read?

**VERIFIED offline.** The display identification data (EDID) backup
routine in `libutlt.so` requests types 1, 2 and 7, in that order.
The firmware's lookup table maps these types to byte offsets
`0x2400`, `0x2500` and `0x2600` from the start of
`nvm_dat`, respectively. Each 256-byte region in the saved image begins
with a 128-byte EDID block with the standard header and a valid checksum.

The fourth region examined, at `0x2700`, was all zeros. The backup routine
skips that region, so the zeros alone do not indicate a missing export block.
The mapping to physical HDMI inputs, a live export and HDMI operation
after a restore remain **OPEN**.

### Does a zero-byte Ambilight marker indicate a damaged backup?

**VERIFIED offline.** The saved GPT places `apdat` at partition 28 on
this unit. The firmware's `install_fpga.sh` checks whether
`/mtd_rwarea/install_ambi_driver` exists before loading the Ambilight
drivers. The check uses the presence of the file alone.

**VERIFIED in a VM.** A read-only mount of the saved `apdat` filesystem
with journal replay disabled showed `install_ambi_driver` at its root as
a regular zero-byte file. An empty file satisfies this presence check.
Driver loading on the TV and Ambilight operation after a restore remain
**OPEN**.
