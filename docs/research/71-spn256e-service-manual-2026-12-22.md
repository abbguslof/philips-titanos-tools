# 71 — `SPN25.6E LA` service manual: lab board identity, specifications, service modes, and repair reference

Date: 2026-12-22
Target: Philips `55PUS8000/12`, service chassis `SPN25.6E LA`, mainboard
`TPD.NT72690.PC762 (T)`, Novatek `NT72690TBG-8C/S`
Document: `Philips SPN25.6E LA service manual.pdf`, 32 pages, `VSM0001`,
release date 2024-06-07
Source: publicly posted on televid-sib.ru; the PDF is not committed (vendor
service documentation, ADR 0005)

Status: **VERIFIED (service manual)** / **OPEN (eMMC pinout and debug pins)**.
The document agrees with the lab board silkscreen in
[doc 48](48-ab-switch-failure-2026-11-22.md) and the XBoot SoC string in
[doc 01](01-boot-chain-xboot-atf.md). No new hardware test was run.

## 1. Scope and verdict

This 32-page service manual covers the `SPN25.6E LA` chassis and the
`55PUS8000/05`, `55PUS8000/12`, and `55PUS8010/12` models. It confirms the
hardware identity of the `55PUS8000/12` and adds the eMMC designator `UE1`
and its two power rails. It is not a full schematic set. Section 6.2 is a
power distribution block diagram, not component-level schematics. The PDF has
no eMMC pinout, no eMMC part marking, no JTAG/debug pin table, and no UART
connector pinout. The field-unit `TPN25.6E LA` and `TPN23.6E LA` manuals do
include full circuit diagrams for those chassis; they do not cover the
`SPN25.6E LA` lab board ([doc 72](72-tpn256e-service-manual-2026-12-22.md),
[doc 73](73-tpn236e-service-manuals-2026-12-23.md)). This manual does not
change the [recovery gate](../guides/recovery-gate.md) or the A/B recovery in
[doc 48](48-ab-switch-failure-2026-11-22.md).

## 2. Document map

| Section | Pages | Contents |
| :--- | :---: | :--- |
| Cover and contents | 1 | Chassis `SPN25.6E LA`, version `VSM0001`, release date 2024-06-07, model list |
| 2 Product specifications | 2 | Model, region, SoC, DDR, eMMC, WiFi, audio, power, panel, electronic block diagram |
| 3 Safety instructions | 3–4 | Safety instructions |
| 4 Software upgrade / factory mode | 5 | `.pkg` methods, NVM update, factory entry `MENU+1+9+9+9+BACK` |
| 5 Main board description | 6–18 | Board photos, technical specification, system block, IC descriptions |
| 6 PCB silkscreen / power tree | 19–20 | Top silkscreen (`TPD.NT72690.PC762 (T)`) and power distribution |
| 7 Troubleshooting | 21–23 | No display, no image, no sound, no backlight, no 12 V_NOR |
| 8 Product views | 24–25 | Six-view product images |
| 9 Exploded view | 26–27 | Mechanical exploded views |
| 10 Disassembly SOP | 28–31 | Service photos and disassembly steps |

## 3. Model coverage and product specifications

| Field | Value | Manual page |
| :--- | :--- | :---: |
| Chassis name | `SPN25.6E LA` | 1 |
| Models covered | `55PUS8000/05`, `55PUS8000/12`, `55PUS8010/12` (EU/UK) | 1, 2 |
| SoC | `NT72690TBG-8C/S`; optional `NT72690TBG-8C/W` | 2, 7 |
| SoC package | LFBGA 21 × 21, 506 balls; quad Cortex-A53 | 7, 9, 13 |
| RAM | 2 GB (block diagram shows DDR4 1 GB + DDR3 1 GB) | 2, 8 |
| eMMC | 8 GB, designator `UE1` | 2, 8, 20 |
| eMMC rails | `1V8_EMMC` from `UL11` (`LC1458CB5TR18` LDO), `3V3_EMMC` from the `UD1` (`LA1212S`) 3V3 rail | 20 |
| WiFi/BT | `RTL8822EU`, 2T2R | 2 |
| Audio amplifier | `AD82088D`, E-TSSOP-24L, 10 W × 2 | 2, 14 |
| RF controller | `CXD6866AER` | 16–18 |
| Panel | BOE, 250 nit minimum; 43/50/55" support; up to 3840 × 2160 | 2, 7 |
| Backboard | BMS, 8000/8010 series | 2 |
| Power supply | 12 V, 6.4 A; 130 W set rating | 2, 20 |
| OS | Titan OS | 7 |

Additional features from page 7:

- TFT LCD panel with V-by-One / Mini-LVDS (TCON) interface; max
  1920 × 1080 and 3840 × 2160.
- Video inputs: ATV PAL/SECAM, DTV DVB-T/T2/C/S/S2; HDMI 480i/480p/720p/
  1080i/1080p/2160P; CEC and ARC on HDMI 1.
- Audio: 2 × 10 W (4 Ω), 100 Hz–15 kHz speaker response; headphone
  150 Hz–15 kHz; optical output PCM/RAW.
- Network: RJ45 10/100 M auto-identification and DHCP.
- USB: software upgrade and multimedia playback; ground-key button
  interface; panel drive 12 V at 1000 mA rms.

`README.md` and `STATE.md` keep the firmware strings `TPA256E` / `TPN256E`.
The manual uses `SPN25.6E LA` as the service chassis name for the same board.
The silkscreen in doc 48 matches page 19 exactly. The board-family name
`715GD542` remains the NVM `board_name`.

## 4. System block and power tree

Page 8's system block shows the `NT72690` with DDR4 1 GB + DDR3 1 GB and
8 GB eMMC, three HDMI ports (UART/CEC/ARC), ATV/DTV and DVB-S/S2 tuners,
USB 0/1, optical SPDIF, RJ45, IR/LED/KEY/WiFi, Ambilight, and V-by-One
panel output.

Page 20's power tree starts from the PSU 12 V / 6.4 A rail. It shows:

- `5V_STB` from `UD5` (`LA1213S`) feeding USB/CI branches.
- `3V3_STB` from `UD1` (`LA1212S`) feeding `3V3_M`, tuner, WiFi, SoC
  `VDD33`/`BVDD33`, `3V3_EMMC`, and the `UL11` LDO.
- `1V8_EMMC` from `UL11` (`LC1458CB5TR18`) to the eMMC `UE1`.
- DDR/core rails including `UD2` (`LC2301`) DDR supply, `UD6` (`SY8105`)
  core 0.97 V, and `UD4` CPU 1.02 V.
- Audio amp `UA1` (`AD82088D`), LNB boost `UT101` (`STI8036B`), and panel
  switch `QW1` (`IMT3407A`) supplied from the 12 V tree.

The page 20 power tree labels the SoC as `NT72564`; pages 2, 7–13 and the
lab XBoot log identify `NT72690` / `NT72690TBG-8C/S`. Treat `NT72564` as a
copy-paste error from another chassis.

## 5. eMMC location and power

Page 20 places the eMMC at `UE1` and shows two supply inputs:

- `1V8_EMMC` from `UL11`, an `LC1458CB5TR18` LDO.
- `3V3_EMMC` from the `UD1` `LA1212S` 3V3 rail.

The page 19 PCB silkscreen places `UE1` inside the front heatsink outline.
That agrees with the physical observation in doc 48 that the eMMC is under
the heatsink. Doc 48 records the package as BGA-153; the service manual does
not state the package or the IC marking.

For probing, the two rails above and the `UE1` outline are the only new
hardware leads. The manual gives no ball map, ISP wiring, or test-point list.

## 6. Software upgrade and factory mode

Page 5 documents three procedures. The example firmware name in the manual is
`PH_2K25_ALL_EU_NT72690_TPN256E_V056.002.058.001_upgrade.pkg`; the lab runs
`TPA256E_V056.002.236.191`. The manual text says to use the version matching
the 8000/8010 series and the correct model package.

### 6.1 `.pkg` update method 1

1. Format the USB drive with no other files.
2. Put the matching `.pkg` file in the USB root.
3. AC off/on. A progress bar should appear; if not, connect UART log or wait
   7 minutes before AC off/on again.
4. Check the version in the factory menu: `MENU+1+9+9+9+BACK`, then OK on
   `0.F/W VERSION` and read `TPV Version`.

### 6.2 Package update method 2

1. Format the USB drive.
2. Extract `pkgbur.7z` and place the files in the USB root.
3. Insert the USB drive, press and hold the button board, and AC off/on.
4. Count 20 seconds, release the button board, wait for the progress bar
   (or UART log; if no bar, wait 8 minutes before AC off/on again).
5. Check the version in the factory menu as above.

### 6.3 NVM update

1. Decompress the NVM files and choose the file for the model (example:
   `PH_EU_32PFS6000_12_PID_3_32PFS6000_1st_3_V03_2024_1203_NT72690_NVM.data`).
2. Format the USB drive and place the `.data` file in the root.
3. Insert the stick and AC off/on.
4. The TV should restart twice after updating NVM; if not, AC off/on once
   after one minute.
5. Check `0.F/W VERSION` → `TPV Version` in the factory menu.

The manual notes that factory-mode parameters are pre-adjusted and should not
be changed without authorization.

## 7. Troubleshooting flowcharts

- **7.1 No display (no picture, no OSD, p. 21):** check `12V_NOR`, `3.3V` /
  `5V` standby, IR/key board, LED indicator, power on/off from MCU, main IC,
  DDR/flash power, LVDS cable, panel/backlight, and power board. If the
  main IC and rails are present, upgrade software.
- **7.2 Backlight but no image (p. 21):** check connector, main IC, then
  upgrade software; with no signal check tuner IC power, tuner I2C bus, tuner
  IC, and main IC. Change NG components if the check fails.
- **7.3 No sound (p. 22):** verify source and speaker connector; if all
  sources are silent check amp power, mute circuit, amp input, main IC, and
  software upgrade.
- **7.4 Main power but no backlight (p. 22):** check `12V_NOR`, `BL_EN` /
  `BL_ADJ`, boost input, `BL OVP`, boost circuit, backlight control IC, and
  backlight connector.
- **7.5 No main power (`12V_NOR`, p. 23):** check `12V_NOR` short to GND,
  rectifier/filter, feedback, AC fuse, AC rectifier/filter, power IC VCC/
  OVP/OCP, and transformer.

## 8. PCB, mechanical, and disassembly

- Page 19 is the top PCB silkscreen for `TPD.NT72690.PC762 (T)`. It labels
  hot/cold areas, `PWR UPGRADE`, `SPDIF`, speaker connectors, LVDS/panel
  connector, and the mainboard outline. `UE1` is inside the heatsink outline.
- Pages 24–27 contain product six views and exploded views; pages 28–31 show
  the service/disassembly sequence:
  1. Remove the base: remove the fixing screws from the fixing bracket and
     take out the left/right bases.
  2. Remove the rear shell: disconnect the mainboard power cable, remove
     rear-shell screws, detach the button-module connector, and lift the
     rear cover slowly.
  3. Remove the mainboard: unplug all connecting wires, remove the fixing
     screws, and lift the board out.
  4. Remove the speakers: release the tape, unplug the speaker connector,
     and take out the speakers.
  5. Remove the WiFi/button panel: unplug the connector, remove the front
     mirror, and replace the WiFi module as a whole if defective.

## 9. Recovery impact

The manual does not provide an ISP path or a new boot-selection method. The
recovery for the original board is still p9 `misc` offset `0x10` = 2 and
eMMC `EXT_CSD` `PARTITION_CONFIG` (index 179) = `0x50`, written with an eMMC
programmer through a BGA-153 socket or ISP adapter. The write still needs the
eMMC pinout or physical probing that this manual does not contain.

Open hardware items:

- Read the eMMC IC marking with the heatsink removed.
- Obtain the full schematic or boardview for `TPD.NT72690.PC762 (T)`.
- Map the eMMC ball/pinout or test points for ISP.
- Verify whether any debug header or JTAG port is exposed beyond the measured
  `SERV.U` UART.

## 10. Manual limits and source handling

- **No component-level schematic.** Page 20 is labelled "Schematic Circuit
  Diagram" in the contents, but the page is a power tree. It has no eMMC or
  SoC ball connections. The field-unit `TPN25.6E LA` and `TPN23.6E LA`
  manuals do contain full circuit diagrams for their own boards.
- **No eMMC part number or pinout.** The manual gives only the 8 GB capacity,
  `UE1` designator, and supply rails. The BGA-153 package detail comes from
  doc 48, not this PDF.
- **No debug pinout.** UART appears in the system block diagram, but the
  manual has no connector pinout. The measured `SERV.U` pinout in
  [doc 07](07-hardware-serv-u.md) remains the source.
- **Page 20 SoC label conflict.** Treat `NT72564` as a copy-paste error;
  pages 2, 7–13 and the lab XBoot log identify `NT72690` /
  `NT72690TBG-8C/S`.
- **Firmware example mismatch.** The page 5 example package is
  `V056.002.058.001`; the lab runs `TPA256E_V056.002.236.191`. Use the
  package that matches the actual model and current firmware.

The service manual is CVTE/TPV proprietary documentation. It is not stored in
this repo. Cite the file name, chassis, version, date, and page numbers above.
The public repository keeps only the extracted hardware and service facts and
the manual's limits.
