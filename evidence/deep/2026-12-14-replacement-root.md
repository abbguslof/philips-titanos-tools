# 2026-12-14 replacement mainboard: setup, root, backup, persistence

Status: **VERIFIED on hardware**. The replacement mainboard is set up on
`TPN256E_V056.002.236.191`, rooted from the USB autoroot stick, backed up
read-only, and given the persistent `customer_env.sh` hook. The root shell came
back on `:2323` after a USB-less cold boot. The boot chain stayed stock.

Target: Philips `55PUS8000/12`, chassis `TPA256E` / `TPN256E`, Novatek NT72690,
firmware `TPN256E_V056.002.236.191`.

The original board remains in the XBoot loop after the 2026-11-22 A/B switch
([A/B failure](2026-11-22-ab-switch-failure.md)). This work is on the
replacement board only. No p9, boot-part, boot-area, or NFSB image was written
on the replacement board.

## Method

The prepared MBR/FAT32 stick had one unlabelled partition and contained
`autoscript.txt`, `autoroot.sh`, `busybox-armhf`, and the manifest. The TV was
cold-booted with the stick in the port enumerating as `sda`. After the menu
delay, `telnetd` listened on `:2323` and `id` returned:

```text
uid=0(root) gid=0(root) groups=0(root) context=system_u:system_r:initrc_t
Linux n22074_linux_tk 6.1.124-gd063554eebf5-ab6 #4 SMP PREEMPT aarch64
```

The read-only backup was pulled over the LAN with the stick's BusyBox `nc`.
The persistent-root installer was fetched over HTTP and run as root. The USB
stick was then removed and the TV cold-booted.

## Backup

The full user area, both boot areas, and the small boot/metadata partitions
were read from the live TV. `sha256sum -c SHA256SUMS` passes on the workstation
and on the local second copy.

| Image | Source | Size | SHA-256 |
| :--- | :--- | ---: | :--- |
| `emmc-user.img` | `/dev/mmcblk0` | 7,818,182,656 | `5c8db7b78af8d8c0ed7f9fe4e5915271d1a725dcd0f0b7c8d6c04b51d422a8ca` |
| `mmcblk0boot0.img` | `/dev/mmcblk0boot0` | 4,194,304 | `eee415012095a8c51be032d1e713ac120211408aeebe029b8791526bbe4d30bd` |
| `mmcblk0boot1.img` | `/dev/mmcblk0boot1` | 4,194,304 | `eee415012095a8c51be032d1e713ac120211408aeebe029b8791526bbe4d30bd` |

The boot areas match `eee415…30bd` and no boot-area write was made. The local
`bootchain-2026-12-14/` directory holds the small partitions and `manifest.json`;
it stays local with the full image. The images are not in this repository.

## Persistent root

The live firmware's `/mtd_apexe/board/run.sh` sources
`/mtd_apdat/customer_env.sh` at line 461. `/mtd_apdat` is a symlink to
`/mtd_rwarea/apdat`. The installer selected the `customer_env` variant and wrote:

```text
/mtd_rwarea/apdat/busybox         1,284,688 bytes, sha256 9b89dbeb…8dcfe
/mtd_rwarea/apdat/root_boot.sh    3,198 bytes
/mtd_rwarea/apdat/customer_env.sh  83 bytes, sources root_boot.sh
```

All three files carry the `system_u:object_r:idtv_data_t` label. The first
cold boot with the stick removed wrote:

```text
=== root_boot start ===
uptime: 2.36 5.65
uid=0(root) gid=0(root) groups=0(root) context=system_u:system_r:initrc_t
telnetd pid 1656
SUCCESS: telnetd listening on :2323
```

The `:2323` raw shell returned `uid=0(root)`, `context=initrc_t`, with
`/media` empty and no `/media/sda1` mount. SELinux stayed `Enforcing` (1) on
policy version 33. `/swdl/autorun.upg` was left untouched.

## Limits

- The replacement backup is local; keep a second copy off the workstation.
- The follow-up carrier, backlight, read-only NFSB, SSH, NAM, and browser-video
  checks are in
  [2026-12-14 replacement baseline](2026-12-14-replacement-baseline.md).
- A deliberately corrupted boot-area restore remains untested. Keep the boot
  chain stock.
- Do not write the original board's p9 image or backup to this board.
