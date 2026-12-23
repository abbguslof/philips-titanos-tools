# 73 — `TPN23.6E LA` service manuals: 2023 and 2024 editions, board map, eMMC parts, and service port

Date: 2026-12-23
Targets: Philips `43PUS7608/12`, `55PUS8108/12`, and `70PUS8108/60`
(`TPN23.6E LA`)
Documents:
- 2023 edition: `TPN23.6E LA` service manual, `3122 785 21680`, 145 pages,
  release date 2023-03-27 (local Russian-named forum download).
- 2024 edition: `TPN23.6E LA` service manual, `3122 785 21878`, 157 pages,
  release date 2024-06-07. SHA-256 of the reviewed copy:
  `b971f19b190b7907cdebbd46844328fedf8f000e49fa8e803c16276485112f4f`.
Source: the 2023 edition is from televid-sib.ru; the 2024 edition was reviewed
in PR #36. The PDFs stay local (vendor service documentation, ADR 0005).

Status: **VERIFIED (service manual)** / **OPEN (fitted 81x8 board revisions)**.
Document review only; no new hardware test was run. These manuals do not cover
the lab board `TPD.NT72690.PC762 (T)` in the `55PUS8000/12`; the lab recovery
in [doc 71](71-spn256e-service-manual-2026-12-22.md) and
[doc 48](48-ab-switch-failure-2026-11-22.md) is unchanged.

## 1. Verdict

Both `TPN23.6E LA` editions include component-level circuit diagrams, PCB net
names, eMMC schematics, power trees, IC data sheets, service modes, and
mechanical procedures. They cover three field units already reported in this
repo:

- `43PUS7608/12`: docs 34, 42, and 67.
- `55PUS8108/12`: doc 41.
- `70PUS8108/60`: doc 33.

The 2023 edition gives the SSB map, eMMC parts, supply rails, and the `CN131`
service port. The 2024 edition resolves the 81x8 schematic question left open
by the 2023 edition: section 9.8 B (page 100) assigns `715GD542M` to the 81x8
series.

## 2. 2023 edition (`3122 785 21680`)

| SSB | Manual coverage | SoC | eMMC at `U408` | Pages |
| :--- | :--- | :--- | :--- | :--- |
| `715GC925C` | 43"/50"/55" 7x08 series (includes `43PUS7608/12`) | `NT72690TBG-8H/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 71–73 |
| `715GBC542M` | 65" 76x7 series | `NT72690TBG-8H/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 91–93 |
| `715GD514` | 65" 7x08 and 75" 76x8 series | `NT72690TBG-8T/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 108–110 |

All three SSB sections use the same Samsung `KLM4G1FETE-B041` 4 GB FBGA-153
eMMC and the same `eMMC3V3`/`V_EMMC` rails. The 4 GB user area matches the
`55PUS8108/12` backup coverage of 3,959,422,976 bytes in doc 41.

The 2023 edition lists `55PUS8108/12` and `70PUS8108/60` in its model table
but has no 81x8 SSB heading. Its `715GBC542M` heading refers to the 65" 76x7
series, not 81x8.

### eMMC connections

The `U408` schematic is on page 73 (`715GC925C`), page 93 (`715GBC542M`), and
page 110 (`715GD514`). The schematic shows:

- `eMMC3V3` on `Vcc` and `V_EMMC` (1.8 V) on `Vccq`.
- 8-bit data bus `eMMC_D0`–`eMMC_D7`, `eMMC_CMD`, and `eMMC_CLK`; the clock
  line has a 33 Ω series resistor `R4022`.
- `EMMC_RST#` / `eMMC_RSTn` with a 4.7 kΩ pull-up `R4026` to `V_EMMC`.
- `TP4001`–`TP4003` test points.

The full `U408` ball map is in the vendor schematic. The repo records the
part, package, rails, and key nets only.

### Service port and EJTAG

Page 85 (`715GC925C`), page 105 (`715GBC542M`), and page 122 (`715GD514`)
show the `CN131` service port with `UART_B_TX`/`UART_B_RX`, 4.7 kΩ pull-ups
`R4102`/`R4103` to `MAIN3V3`, and test points `TP455`/`TP466`. The SoC EJTAG
nets `671_EJTAG_TMS`, `671_EJTAG_TCK`, `671_EJTAG_TDO`, `671_EJTAG_TDI`, and
`671_EJTAG_TRST` use pull-ups `R4111`–`R4114` and a 47 kΩ pull-down `R4101`.
Page 110 (`715GD514`) also shows a `BOOT_RECOVER` net near the bootstrap block;
its function is not described in the text and is not tested.

## 3. 2024 edition (`3122 785 21878`)

The cover lists `55PUS8108/12`, `70PUS8108/60`, and the `NT72690` platform.
Page 44 lists multiple production variants. Section 9.8 B (page 100) assigns
the `715GD542M` schematic to the 81x8 series, shared with the 8008 and 8109
series. Sheet 9-8-3 (page 102) shows `NT72690TBG-8H/S` and the Samsung
`KLM4G1FETE-B041` 4 GB eMMC at `U408`, matching the 2023 edition's eMMC part
and rails.

Sheet 9-8-15 (page 114) shows `CN131` as a side UART connector. **INFERRED:**
`CN131` is a candidate for the external `SERV.U` socket on this unit; the
socket identity was not measured on the `55PUS8108/12`. The measured lab
`SERV.U` pinout in [doc 07](07-hardware-serv-u.md) remains separate.

The `715GD542` value also appears in the saved `55PUS8108/12` NVM
configuration, but the template cannot identify the fitted board. Its full
part number and revision remain **OPEN** pending a physical label check. The
2023 edition's `715GBC542M` heading for the 65" 76x7 series stays separate.

## 4. Other manual content

Both editions include:

- Service modes and remote sequences (SAM, factory mode, CSM), software
  upgrade methods, error codes, and panel set option tables.
- Power architecture and power trees for each SSB/PSU family.
- Full circuit diagrams for the SSB, PSU, LVDS/VBO, HDMI, tuner, WiFi/BT,
  USB, GPIO, bootstrap, and backlight sections.
- Bootstrap tables for `BS` pins, STBC/CPU boot source, eMMC bus width, and
  security boot.
- Mechanical cable dressing, panel removal, and styling sheets.

Keep the PDFs local and cite the manual number and page when extracting more
facts.

## 5. Repo impact

- The lab recovery path in doc 71 and doc 48 is unchanged.
- `43PUS7608/12`, `55PUS8108/12`, and `70PUS8108/60` gain confirmed board
  families, SoC variants, eMMC parts, and service-port locations. The 2024
  edition gives the 81x8 schematic reference. The model rows, field reports,
  and evidence notes link here.
- Fitted board revisions remain **OPEN**. No eMMC or boot-area write is implied
  for any field unit.
