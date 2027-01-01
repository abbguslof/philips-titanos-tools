# Recovery gate: back up the eMMC before boot-chain work

Status: **VERIFIED backup**, **same-byte restore tested on both boot areas**.
A deliberately corrupted boot area is still untested. The A/B switch to slot 0
is **TESTED-NEGATIVE**; the boot-selection recovery is below. This is the gate
from the
[deep jailbreak roadmap](../research/25-deep-jailbreak-roadmap.md) and
[recovery engineering](../research/26-recovery-engineering.md).

Do not write a boot area, a boot image, or the update environment until you
have a full backup and a tested restore. A cold boot is not a recovery for a
corrupted bootloader.

## What to back up

- `/dev/mmcblk0` (7,634,944 KiB user area).
- `/dev/mmcblk0boot0` and `/dev/mmcblk0boot1` (4 MiB each).
- The boot metadata: `p1`, `p2`, `p9`, `p11`, `p36`, and the NFSB headers.
- Keep the backup off the TV in two independent copies.

## Path A: ext4 USB on the TV

Use this when the TV can mount the target filesystem. The tested TV supports
ext4, ext2, ext3, vfat, msdos, iso9660, ntfs, and fuse. It has no exFAT driver.

```sh
# workstation: format a spare USB as ext4
sudo -n wipefs -a /dev/sdX
sudo -n sfdisk /dev/sdX <<'EOF'
label: dos
,,83
EOF
sudo -n mkfs.ext4 -L TITANBK /dev/sdX1
```

```sh
# TV, as root
mount -t ext4 /dev/sda1 /media/sda1
df -Pk /media/sda1          # need at least 7,651,328 KiB free
/tmp/busybox wget -O /tmp/emmc_backup.sh http://<WORKSTATION_IP>:8000/payloads/emmc_backup.sh
sh /tmp/emmc_backup.sh /media/sda1
cd /media/sda1 && sha256sum -c SHA256SUMS
```

`payloads/emmc_backup.sh` refuses a target that is not a `/dev/sd*` device, a
`vfat`/`msdos` target, or a target with less than 7,651,328 KiB free.

## Path B: network pull to the workstation

Use this when the drive is not mountable on the TV, for example an exFAT media
drive. The pull is read-only on the TV and supports files over 4 GiB on the
workstation side.

```sh
# workstation
mkdir -p /path/to/backup && cd /path/to/backup
ssh -p 2222 root@<TV_IP> 'dd if=/dev/mmcblk0boot0 bs=4096' > mmcblk0boot0.img
ssh -p 2222 root@<TV_IP> 'dd if=/dev/mmcblk0boot1 bs=4096' > mmcblk0boot1.img
ssh -p 2222 root@<TV_IP> 'sha256sum /dev/mmcblk0boot0 /dev/mmcblk0boot1'
sha256sum mmcblk0boot0.img mmcblk0boot1.img
```

The boot areas do not change while the TV runs, so a hash on the TV after the
pull must match the local one. The user area does change: the running system
writes its data partitions. Hash it on the TV while it streams. `/tmp` is a
tmpfs of about 700 MiB, so the copy for the hash goes through a FIFO:

```sh
# workstation; BB is the busybox that root_boot.sh or autoroot copied to /tmp
ssh -p 2222 root@<TV_IP> 'BB=/tmp/persist/busybox; rm -f /tmp/bk.fifo; $BB mkfifo /tmp/bk.fifo
  $BB sha256sum < /tmp/bk.fifo > /tmp/bk.sha & dd if=/dev/mmcblk0 bs=1048576 2>/dev/null | $BB tee /tmp/bk.fifo; wait' > emmc-user.img
ssh -p 2222 root@<TV_IP> 'cat /tmp/bk.sha; rm -f /tmp/bk.fifo /tmp/bk.sha'
sha256sum emmc-user.img
```

The two user-area digests must match. Then write `SHA256SUMS` and check it on
a second machine.

The 2026-11-14 backup used this path because the available media drive is
exFAT and the TV has no exFAT driver. See
[the backup evidence](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2026-11-14-emmc-backup.md).
The 2027-01-01 backup of the replacement board after its firmware update used
the FIFO pull above; see
[the update evidence](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2027-01-01-lab-ota-032.md).

Take a new backup after every firmware update. An update rewrites a slot and
can rewrite both boot areas, so an older backup no longer matches the TV.

For the boot and metadata partitions, use the repo tool:

```sh
python3 tools/bootchain_dump.py --host <TV_IP> --full-boot --out dist/bootchain/<date>
python3 tools/bootchain_inspect.py --dir dist/bootchain/<date>
```

## Verify

- `emmc-user.img` is 7,818,182,656 bytes.
- Each boot area image is 4,194,304 bytes.
- The boot-area and `p9` digests match on the TV and on the workstation.
- The user-area digest from the stream matches the local file.
- `sha256sum -c SHA256SUMS` passes on a second machine.
- The bootchain manifest records a `sha256` and `complete: true` for each item.
- Keep a second copy on a different device.

## Restore test

Do this before any modified payload. It is a write.

1. Read the boot area and the selected metadata partitions.
2. Keep two verified copies.
3. Write the same bytes back to the same area.
4. Cold boot and verify the stock boot log and the root shell.

2026-11-14 result: the stock bytes were written back to `mmcblk0boot0` and
`mmcblk0boot1`, read back, and cold-booted after each write. Both boots
returned `uid=0` with a fresh uptime and a new `root_boot.ready`; both areas
stayed `force_ro=1` and hash `eee415…`. The same-byte restore is verified.

Do not use a modified image for the first restore test. Recovery from a
deliberately corrupted boot area is still untested; it needs the eMMC
boot-area selection or ISP/JTAG path.

## If the boot selection is wrong

This section is for the original board. A failed A/B selection leaves the XBoot loop: `boot_area:0`, `lnikauth fail`,
`BC over limit`. The eMMC data is intact; the p9 and boot-part values are
wrong. This is not a data restore.

The pre-failure live pair is slot 1/boot1. Recover it with:
- p9 `misc` offset `0x10` = `02 00 00 00` (or the live p9 image, sha256
  `7e8fca3d…`).
- eMMC `EXT_CSD` `PARTITION_CONFIG` (index 179) = `0x50` (boot part 2).

The write needs an eMMC programmer (RT809H, Easy JTAG, Medusa) through a
BGA-153 socket or ISP adapter, or a shop. A soldering iron alone cannot
program the eMMC. The eMMC is a BGA-153 under the front heatsink. The
[`SPN25.6E LA` service manual note](../research/71-spn256e-service-manual-2026-12-22.md)
identifies the eMMC as `UE1`, powered by `1V8_EMMC` from `UL11` and
`3V3_EMMC` from the `UD1` 3V3 rail, and places `UE1` inside the heatsink
outline. The manual has no component-level schematics or eMMC pinout, so ISP
wiring still needs a full schematic/boardview or physical probing. The p9
image and the full backup stay local.

The A/B switch to the update slot 0 is TESTED-NEGATIVE; slot 0 fails
`lnikauth`. Do not repeat it. See
[the A/B failure](../research/48-ab-switch-failure-2026-11-22.md). A replacement
mainboard is installed, set up, and persistently rooted with a verified
read-only backup; the p9 image and backup above belong to the original board.
Do not write them to the replacement board.

## Stop conditions

- No full backup.
- No verified restore of a deliberately corrupted boot area.
- No way to select or recover the boot area.
- No way to write the p9 or the eMMC boot part.
- Any uncertainty about the partition's role.
- Field units: do not write.

The update-path analysis and the prepared dump-only test package are in
[research/30](../research/30-update-path-2026-11-14.md). The package is blocked
on this gate.
