# 71 — `SPN25.6E LA` service manual: confirmed board ID, SoC SKU, and eMMC designator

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

## 1. Verdict

The manual confirms the hardware identity of the `55PUS8000/12` and adds one
useful recovery detail: the eMMC designator `UE1` and its two power rails. It
is not a full schematic set. Section 6.2 is a power distribution block
diagram, not component-level schematics. The PDF has no eMMC pinout, no eMMC
part marking, no JTAG/debug pin table, and no UART connector pinout. The
field-unit `TPN25.6E LA` and `TPN23.6E LA` manuals do include full circuit
diagrams for those chassis; they do not cover the `SPN25.6E LA` lab board
([doc 72](72-tpn256e-service-manual-2026-12-22.md),
[doc 73](73-tpn236e-service-manuals-2026-12-23.md)). This manual does
not change the
[recovery gate](../guides/recovery-gate.md) or the A/B recovery in
[doc 48](48-ab-switch-failure-2026-11-22.md).

## 2. Confirmed values

| Field | Value | Manual page |
| :--- | :--- | :--- |
| Chassis name | `SPN25.6E LA` | 1 |
| Models covered | `55PUS8000/05`, `55PUS8000/12`, `55PUS8010/12` (EU/UK) | 1, 2 |
| Mainboard silkscreen | `TPD.NT72690.PC762 (T)` | 7, 19 |
| SoC | `NT72690TBG-8C/S`; optional `NT72690TBG-8C/W` | 2, 7 |
| SoC package | LFBGA 21 x 21, 506 balls; quad Cortex-A53 | 7, 9, 13 |
| RAM | 2 GB | 2, 8 |
| eMMC | 8 GB, designator `UE1` | 2, 8, 20 |
| eMMC rails | `1V8_EMMC` from `UL11` (`LC1458CB5TR18` LDO), `3V3_EMMC` from the `UD1` (`LA1212S`) 3V3 rail | 20 |
| WiFi/BT | `RTL8822EU` | 2 |
| Audio amplifier | `AD82088D`, E-TSSOP-24L | 2, 14 |
| RF controller | `CXD6866AER` | 16–18 |
| Panel | BOE, 250 nit minimum, up to 3840 x 2160 | 2, 7 |
| Power supply | 12 V, 6.4 A; 130 W set rating | 2, 20 |

`README.md` and `STATE.md` keep the firmware strings `TPA256E` / `TPN256E`.
The manual uses `SPN25.6E LA` as the service chassis name for the same board.
The silkscreen in doc 48 matches page 19 exactly. The board-family name
`715GD542` remains the NVM `board_name`.

## 3. eMMC location and power

Page 20 places the eMMC at `UE1` and shows two supply inputs:

- `1V8_EMMC` from `UL11`, an `LC1458CB5TR18` LDO.
- `3V3_EMMC` from the `UD1` `LA1212S` 3V3 rail.

The page 19 PCB silkscreen places `UE1` inside the front heatsink outline.
That agrees with the physical observation in doc 48 that the eMMC is under
the heatsink. Doc 48 records the package as BGA-153; the service manual does
not state the package or the IC marking.

For probing, the two rails above and the `UE1` outline are the only new
hardware leads. The manual gives no ball map, ISP wiring, or test-point list.

## 4. Manual contents and limits

| Section | Pages | Contents |
| :--- | :--- | :--- |
| Product specifications | 1–2 | Model list, chassis, BOM summary, block diagram |
| Safety | 3–4 | Safety instructions |
| Software upgrade and factory mode | 5 | USB `.pkg` methods, NVM update, factory entry `MENU+1+9+9+9+BACK` |
| Main board description | 6–18 | Board photos, features, system block, power tree, IC descriptions |
| PCB silkscreen | 19–20 | Top silkscreen and power distribution diagram |
| Troubleshooting | 21–23 | Flowcharts for no display, no image, no sound, no backlight, no 12V_NOR |
| Mechanical | 24–31 | Product views, exploded view, disassembly |

Limits that matter for recovery work:

- **No component-level schematic.** Page 20 is labelled "Schematic Circuit
  Diagram" in the contents, but the page is a power tree. It has no eMMC or
  SoC ball connections.
- **No eMMC part number or pinout.** The manual gives only the 8 GB capacity,
  `UE1` designator, and supply rails. The BGA-153 package detail comes from
  doc 48, not this PDF.
- **No debug pinout.** UART appears in the system block diagram, but the
  manual has no connector pinout. The measured `SERV.U` pinout in
  [doc 07](07-hardware-serv-u.md) remains the source.
- **Page 20 SoC label conflict.** The power tree labels `U1` as `NT72564`.
  Pages 2, 7–13 and the lab XBoot log identify `NT72690` /
  `NT72690TBG-8C/S`. Treat `NT72564` as a copy-paste error from another
  chassis and do not use it to identify the SoC.

## 5. Recovery impact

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

## 6. Source handling

The service manual is CVTE/TPV proprietary documentation. It is not stored in
this repo. Cite the file name, chassis, version, date, and page numbers above.
The public repository keeps only the extracted hardware facts and the manual's
limits.
