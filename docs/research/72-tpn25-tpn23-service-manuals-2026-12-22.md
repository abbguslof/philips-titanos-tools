# 72 — `TPN25.6E LA` and `TPN23.6E LA` service manuals: SSB map, eMMC parts, and service ports

Date: 2026-12-22
Targets: Philips field units in this repo covered by the manuals:
`50PUS7810/12` (`TPN25.6E LA`), `43PUS7608/12`, `55PUS8108/12`, and
`70PUS8108/60` (`TPN23.6E LA`)
Documents:

- `TPN25.6E LA__312278521970_250311.pdf`, 176 pages, `3122 785 21970`,
  release date 2025-03-11. Two local copies share the same page count and
  manual number; the second is the Russian-named forum download.
- `TPN23.6E LA` service manual, `3122 785 21680`, 145 pages, release date
  2023-03-27 (local Russian-named forum download).
- `TPN23.6E LA` service manual, `3122 785 21878`, 157 pages, release date
  2024-06-07. SHA-256 of the reviewed copy:
  `b971f19b190b7907cdebbd46844328fedf8f000e49fa8e803c16276485112f4f`.

Source for the first two manuals: televid-sib.ru. The PDFs stay local
(vendor service documentation, ADR 0005).

Status: **VERIFIED (service manual)** / **OPEN (fitted 81x8 board revisions)**.
No new hardware test was run. These manuals do not cover the lab
board `TPD.NT72690.PC762 (T)` in the `55PUS8000/12`; the lab recovery in
[doc 71](71-spn256e-service-manual-2026-12-22.md) and
[doc 48](48-ab-switch-failure-2026-11-22.md) is unchanged.

## 1. Verdict

Unlike the 32-page `SPN25.6E LA` manual in doc 71, these manuals include
component-level circuit diagrams, PCB net names, eMMC schematics, power
trees, IC data sheets, service modes, and mechanical procedures. They cover
four field units already reported in this repo:

- `TPN25.6E LA`: `50PUS7810/12` (doc 50 and doc 62).
- `TPN23.6E LA`: `43PUS7608/12` (docs 34, 42, and 67), `55PUS8108/12`
  (doc 41), and `70PUS8108/60` (doc 33).

The useful additions are the SSB board-to-model map, exact SoC and eMMC part
numbers, eMMC supply rails, and the internal `CN131` service port and EJTAG
test points. The manuals stay local and only the extracted facts are recorded
here.

## 2. `TPN25.6E LA`: board map and parts

The manual lists `50PUS7810/12` in its model table and covers the 50"/55"
7800 series in the `715GF061C` SSB section.

| SSB | Manual coverage | SoC | eMMC at `U408` | Pages |
| :--- | :--- | :--- | :--- | :--- |
| `715GF101C` | 43" 7200/78x0/8200 series | `NT72690TBG-8C/W` | Samsung `KLM8G1GETF-B041`, 8 GB FBGA-153 | 73–75 |
| `715GF061C` | 43"/50"/55" 85x0 and 8600, 50"/55" 7800 series | `NT72690TBG-8C/W` | Samsung `KLM8G1GETF-B041`, 8 GB FBGA-153 | 94–96 |
| `715GE795` | 65" 7200/78x0/8200/85x0, 75" 78x0 series | `NT72690TBG-8T/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 114–116 |
| `715GF129M` | 75" 85x0 series | `NT72690TBG-8T/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 131–133 |

For `50PUS7810/12`, the relevant board is `715GF061C`. Page 39 also lists its
panel `TPT500WR-QVN04.U`, panel ID `S1B2B`, and set option code `17`.

### eMMC connections

The `U408` schematic is on page 75 (`715GF101C`) and page 96 (`715GF061C`) for
the 8 GB part, and page 116/page 133 for the 4 GB part. The schematic shows:

- `eMMC3V3` on `Vcc` and `V_EMMC` (1.8 V) on `Vccq`.
- 8-bit data bus `eMMC_D0`–`eMMC_D7`, `eMMC_CMD`, and `eMMC_CLK`; the clock
  line has a 33 Ω series resistor `R4022`.
- `EMMC_RST#` / `eMMC_RSTn` with a 4.7 kΩ pull-up `R4026` to `V_EMMC`.
- `eMMC_DS` and test points `TP4001`–`TP4003`.

The full `U408` ball map is in the vendor schematic. The repo records the
part, package, rails, and key nets only.

### Service port and EJTAG

On `715GF101C` and `715GF061C`, page 87 and page 108 show the internal
`SERVICE PORT` connector `CN131` with `UART_B_RX` and `UART_B_TX`, 4.7 kΩ
pull-ups `R4102`/`R4103` to `MAIN3V3`, and 100 Ω series resistors
`R123`/`R124`. The same pages bring the EJTAG nets
`671_EJTAG_TDI`, `671_EJTAG_TDO`, `671_EJTAG_TMS`, `671_EJTAG_TCK`, and
`671_EJTAG_TRST` to test points `TP80`–`TP84`.

The 65"/75" boards (`715GE795`, `715GF129M`) show the `CN131` service port
and UART nets with `TP455`/`TP466` on page 128 and page 145; they do not show
the `TP80`–`TP84` test-point set in the extracted schematic text. The manual
does not document these as external connectors.

## 3. `TPN23.6E LA`: board map and parts

The table and service-port page numbers below refer to `3122 785 21680` (2023).

| SSB | Manual coverage | SoC | eMMC at `U408` | Pages |
| :--- | :--- | :--- | :--- | :--- |
| `715GC925C` | 43"/50"/55" 7x08 series (includes `43PUS7608/12`) | `NT72690TBG-8H/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 71–73 |
| `715GBC542M` | 65" 76x7 series | `NT72690TBG-8H/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 91–93 |
| `715GD514` | 65" 7x08 and 75" 76x8 series | `NT72690TBG-8T/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 108–110 |

All three SSB sections use the same Samsung `KLM4G1FETE-B041` 4 GB FBGA-153
eMMC and the same `eMMC3V3`/`V_EMMC` rails. The 4 GB user area matches the
`55PUS8108/12` backup coverage of 3,959,422,976 bytes in doc 41.

### Which schematic covers the 81x8 series?

The 2023 edition lists `55PUS8108/12` and `70PUS8108/60` but has no 81x8
SSB heading. Its `715GBC542M` heading refers to the 65" 76x7 series.

**VERIFIED in the 2024 edition** (`3122 785 21878`). Both models appear
on the cover. For 81x8, use section 9.8 B, p. 100 (`715GD542M`), shared
with the 8008 and 8109 series. Sheet 9-8-3 on p. 102 shows the
`NT72690TBG-8H/S` and Samsung `KLM4G1FETE-B041` 4 GB eMMC at `U408`.

The drawings identify the design family. The `715GD542` value in the
[55PUS8108/12 backup](41-tpn236e-55pus8108-2026-11-21.md) also occurs
in a model template. Check the physical label before selecting a replacement.

### Service port and EJTAG

Page 85 (`715GC925C`), page 105 (`715GBC542M`), and page 122 (`715GD514`)
show the internal `CN131` service port with `UART_B_TX`/`UART_B_RX`, 4.7 kΩ
pull-ups `R4102`/`R4103` to `MAIN3V3`, and test points `TP455`/`TP466`. The
SoC EJTAG nets `671_EJTAG_TMS`, `671_EJTAG_TCK`, `671_EJTAG_TDO`,
`671_EJTAG_TDI`, and `671_EJTAG_TRST` use pull-ups `R4111`–`R4114` and a
47 kΩ pull-down `R4101`. Page 110 (`715GD514`) also shows a `BOOT_RECOVER`
net near the bootstrap block; its function is not described in the text and
is not tested.

## 4. Other manual content

Both chassis manuals include:

- Service modes and remote sequences (SAM, factory mode, CSM), software
  upgrade methods, error codes, and panel set option tables.
- Power architecture and power trees for each SSB/PSU family.
- Full circuit diagrams for the SSB, PSU, LVDS/VBO, HDMI, tuner, WiFi/BT,
  USB, GPIO, bootstrap, and backlight sections.
- Bootstrap tables for `BS` pins, STBC/CPU boot source, eMMC bus width, and
  security boot.
- Mechanical cable dressing, panel removal, and styling sheets.

These are vendor reference documents. Keep them local and cite the manual
number and page when extracting more facts.

## 5. Repo impact

- The lab recovery path in doc 71 and doc 48 is unchanged.
- Field units gain confirmed board families, SoC variants, eMMC parts, and
  service-port locations. The model rows, field reports, and hardware notes
  link here.
- The 2024 manual identifies the 81x8 schematic. Fitted board revisions
  remain **OPEN**. No eMMC or boot-area write is implied for any field unit.
