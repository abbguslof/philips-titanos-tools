# 2026-11-22 A/B switch: slot 0 is not licensed

Status: **TESTED-NEGATIVE / RECOVERY.** The A/B switch to the update slot 0
fails the XBoot `lnikauth` check. The original board remains in the XBoot loop;
the old slot 1/boot1 is intact. A replacement mainboard is installed, set up,
rooted from the USB stick, and persistently rooted on 2026-12-14; see
[STATE](https://github.com/abbguslof/philips-titanos-tools/blob/main/STATE.md) and
[replacement root evidence](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2026-12-14-replacement-root.md).
The recovery below applies only to the original board.

Target: Philips `55PUS8000/12`, mainboard `TPD.NT72690.PC762 (T)`, firmware
`TPA256E_V056.002.236.191`, kernel `6.1.124-gd063554eebf5-ab6`.

Method: [Level 4 boot-chain map](46-level4-boot-chain-map-2026-11-22.md), the
p9/boot-part switch, and the XBoot serial log.

## What changed

The pre-failure boot ran slot 1/boot1: XBoot rev `2a4184c`, p20 rootfs, p9
`DBFG` at `0x10` = 2, eMMC `PARTITION_CONFIG` = `0x50`, `lnikauth pass`.

The vendor update wrote slot 0/boot0: XBoot rev `5539e53bf`, p19 rootfs. The
TV never booted it.

The A/B test set p9 `0x10` = 1 and the eMMC boot part to 1
(`PARTITION_CONFIG` `0x48`), then rebooted to select slot 0.

## Result

The XBoot booted boot_area 0 and printed:

```text
boot_area: 0
[Secure] RPMB: 1, mode: 0
boot counter = 1
OBR,PowerOnEvt:LONG_PRESS_TO_OBR(38), IsBCOverLimit:0, need_mirror:0, switched:0, dual_all_same:0, addon_stats =2
Not allow to toggle boot area, reboot and try to let idtv clear DB.
[DEBUG]uart mode:0, sign:UMFG
lnikauth fail !
boot counter = 5
BC over limit
```

The known-good log from slot 1:

```text
boot_area: 1
boot counter = 1
OBR,PowerOnEvt:RC ON(3), IsBCOverLimit:0, need_mirror:0, switched:1, dual_all_same:0, addon_stats =2
[DEBUG]uart mode:0, sign:UMFG
lnikauth pass !
```

## Findings

- The `bc` field in the XBoot log is the p9 DBFG at `0x10`. Slot 1 boots with
  `bc:2`; the failing selection has `bc:1`. The p9 word selects the boot pair.
- Slot 0 fails `lnikauth`; slot 1 passes. The license is tied to the pair. The
  vendor update wrote slot 0 but did not license it. The earlier notes called
  slot 0 active; the live boot was slot 1.
- The eMMC boot part selects boot0 or boot1. The boot part alone does not
  override the p9 DBFG; the boot chain re-syncs the boot part to the DBFG. The
  app-layer `nvtfw_emmc_sync_dbflag_boot_part` does the same at runtime.
- The OBR cannot toggle the boot area while the DB says slot 0 and the boot
  counter reaches the limit. The `idtv` app clears the DB; slot 0 cannot boot
  `idtv`.
- The eMMC data is intact. The p9 DBFG and the boot part are the only changes.
  Slot 1/boot1 remains the licensed pair.
- The eMMC is a BGA-153 under the front heatsink. The pink pad on the back is a
  thermal pad, not the eMMC. The `EVA3`/`JPB` test pads, the `JTAG` (SoC), the
  HDMI labels, the `PWR UPGRADE` 12 V/GND connector, and the TCON are not the
  eMMC.
- The [`SPN25.6E LA` service manual](71-spn256e-service-manual-2026-12-22.md)
  confirms board `TPD.NT72690.PC762 (T)`, SoC `NT72690TBG-8C/S`, and the 8 GB
  eMMC `UE1` on `1V8_EMMC`/`3V3_EMMC`. It has no component-level schematic,
  eMMC pinout, or debug pin table.
- The app-layer `nvtfw_enable_secure_boot` / `nvtfw_process_vtbl_cb` bypass
  changes only the userspace update path. It does not change the XBoot
  `lnikauth` check.
- The replacement mainboard is a different unit. Do not write the original
  board's p9 image, eMMC backup, or boot areas to it.

## Recovery

Write p9 `0x10` = `02 00 00 00`, or the live p9 image (sha256
`7e8fca3d…`). Set eMMC `EXT_CSD` `PARTITION_CONFIG` (index 179) = `0x50`
(boot part 2 / boot1). The XBoot rev `2a4184c` then boots boot1 with
`lnikauth pass`, Linux, root, and persistence.

The write needs an eMMC programmer (RT809H, Easy JTAG, Medusa) through a
BGA-153 socket or ISP adapter, or the 2026-11-14 full backup. A soldering iron
alone cannot program the eMMC. The service manual identifies the eMMC as `UE1`
and its supply rails, but has no eMMC pinout; ISP wiring still needs a full
schematic/boardview or physical probing
([doc 71](71-spn256e-service-manual-2026-12-22.md)). The board can go to a
shop; the p9 image and the two values are the whole brief.

The live p9 image, the full backup, and the board photos stay local. The board
photos contain serials and QR codes; they are not committed.

## Follow-up: slot 0 boots after a network update (2027-01-01)

The replacement board took a network update to `TPN256E_V056.010.032.001` in
December 2026. That update wrote slot 0, set `DBFG` `0x10` to `1`, and the
board boots slot 0 (`root=/dev/mmcblk0p19`, UMFG `p1` `0`, `p2` `1`). Both
boot areas hold the same new XBoot. So `lnikauth` does not reject slot 0 as
such. On the original board, the switch was manual, after a USB update that
left slot 1 active. Which step of the network update licenses the slot is
still open. See [the update evidence](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2027-01-01-lab-ota-032.md).

## Follow-up: `p9` comparison (2027-01-01)

Two `p9` images were compared offline. Nothing was read from or written to a
TV for this step.

- **Original board** after the VER40 USB update, 2026-11-22
  (`dist/bootchain/20261122T121343Z/p9-misc.bin`): slot 0 written, slot 1
  active, slot 0 fails `lnikauth`.
- **Replacement board** after the network update to `032`, 2027-01-01
  (the local `mmcblk0p9.img` backup, sha256 `fbf0956f…6c09ff`): slot 0 written and active, slot
  0 passes.

`tools/boot_metadata.py` decodes the same records in both, and the two `PPCH`
tables are identical. Of 8 MiB, only 190 bytes differ, all in the first
16 KiB:

| Offset | Record | Original board | Replacement board |
| :--- | :--- | :--- | :--- |
| `0x04`–`0x0c` | `DBFG` words 1–3 | `1`, `1`, `1` | `0`, `0`, `0` |
| `0x10` | `DBFG` boot pair | `2` (slot 1) | `1` (slot 0) |
| `0x200` | `UPFG` | magic present, rest zero | all zero |
| `0x1004`, `0x1023` | `FWVR` | `rev:191` | `rev:001` |
| `0x120e`–`0x121f`, `0x240e`–`0x241f` | NVHC `xboot` 24-byte field (doc 46) | non-zero, the same in both slots | zero in both slots |
| `0x1380`, `0x2580` | NVHC `kernel` length (sectors) | `0xb800` | `0xf000` |
| `0x1bc0`–`0x1bff`, `0x2dc0`–`0x2dff` | 64 bytes after each NVHC table | **the same in both slots** | first 32 bytes **differ per slot**, last 32 bytes shared |
| `0x3608`, `0x3610`–`0x3614` | `UPST` | `0`; `a5 cd ab e5 02` | `1`; `01 02 a7 0f 00` |
| `0x3e31`–`0x3e37` | upgrade history name | `V056.002.127.021_upgrade` | `V056.002.236.143_upgrade` |

The 64-byte value reads as two 32-byte halves. On the replacement board, the
two NVHC tables differ only in the ten `0`/`1` partition-name bytes. Their
first halves differ completely, and their second halves are equal. Neither
half, nor the whole value, is an MD5, SHA-1, SHA-256, SHA-512, SHA3-512 or
BLAKE2b digest of the table over any 4-byte-aligned range tested. That fits
a keyed MAC or a signature, but this comparison does not prove it.

Reading (**INFERRED**):

- The USB update left two traces on the original board: a set `UPFG`
  record, and a slot 0 table whose 64-byte value matches slot 1, as if it
  was never refreshed. The network update left neither on the replacement board.
  This points to an update that did not finish, and to the per-slot value as
  what `lnikauth` checks.
- If the value is keyed, a modified slot table cannot be given a valid
  one. Level 4 then still needs the signing key or a verifier bug
  ([doc 25](25-deep-jailbreak-roadmap.md)), and a `p9` edit alone does not
  help. `p9` writes stay off the universal track either way.
- The comparison spans two boards, so some differences may be per-board. A
  same-board comparison needs the replacement board's 2026-12-14 backup:
  `p9` starts at sector 120,832 (byte offset `0x3b00000`) of `/dev/mmcblk0`
  and is 16,384 sectors (8 MiB) long. The offset was checked against the
  2027-01-01 image.

## Limits

- The recovery write is not done on the original board. It remains in the
  XBoot loop; the replacement board is set up, rooted, and backed up.
- The eMMC BGA and heatsink access are unproven; the board may go to a shop.
- The slot 0 license and the vendor update activation remain unresolved. A
  network update does activate slot 0 on the replacement board (follow-up
  above); the step that licenses it is unknown.
- No modified boot-area write.

## Evidence

[2026-11-22 A/B switch failure](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/deep/2026-11-22-ab-switch-failure.md).

## Related

- [Level 4 boot-chain map](46-level4-boot-chain-map-2026-11-22.md)
- [App-layer update gate](31-app-update-gate-2026-11-14.md)
- [Recovery engineering](26-recovery-engineering.md)
- [Recovery gate](../guides/recovery-gate.md)
