# 72 — `TPN25.6E LA` service manual: board map, eMMC parts, and service port

Date: 2026-12-22
Target: Philips `50PUS7810/12` (`TPN25.6E LA`)
Document: `TPN25.6E LA__312278521970_250311.pdf`, 176 pages, `3122 785 21970`,
release date 2025-03-11. Two local copies share the same page count and manual
number; the second is the Russian-named forum download.
Source: televid-sib.ru; the PDF is not committed (vendor service documentation,
ADR 0005)

Status: **VERIFIED (service manual)**. Document review only; no new hardware
test was run. The manual does not cover the lab board
`TPD.NT72690.PC762 (T)` in the `55PUS8000/12`; the lab recovery in
[doc 71](71-spn256e-service-manual-2026-12-22.md) and
[doc 48](48-ab-switch-failure-2026-11-22.md) is unchanged.

## 1. Verdict

Unlike the 32-page `SPN25.6E LA` manual in doc 71, this manual includes
component-level circuit diagrams, PCB net names, eMMC schematics, power
trees, IC data sheets, service modes, and mechanical procedures. It covers
`50PUS7810/12` from
[doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md) and
[doc 62](62-live-raw-emmc-at-rest-035-2026-12-14.md).

The useful additions are the SSB board-to-model map, exact SoC and eMMC part
numbers, eMMC supply rails, and the `CN131` service port and EJTAG test
points. The manual stays local and only the extracted facts are recorded here.

## 2. Board map and parts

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

## 3. eMMC connections

The `U408` schematic is on page 75 (`715GF101C`) and page 96 (`715GF061C`) for
the 8 GB part, and page 116/page 133 for the 4 GB part. The schematic shows:

- `eMMC3V3` on `Vcc` and `V_EMMC` (1.8 V) on `Vccq`.
- 8-bit data bus `eMMC_D0`–`eMMC_D7`, `eMMC_CMD`, and `eMMC_CLK`; the clock
  line has a 33 Ω series resistor `R4022`.
- `EMMC_RST#` / `eMMC_RSTn` with a 4.7 kΩ pull-up `R4026` to `V_EMMC`.
- `eMMC_DS` and test points `TP4001`–`TP4003`.

The full `U408` ball map is in the vendor schematic. The repo records the
part, package, rails, and key nets only.

## 4. Service port and EJTAG

On `715GF101C` and `715GF061C`, page 87 and page 108 show the `SERVICE PORT`
connector `CN131` with `UART_B_RX` and `UART_B_TX`, 4.7 kΩ pull-ups
`R4102`/`R4103` to `MAIN3V3`, and 100 Ω series resistors `R123`/`R124`. The
same pages bring the EJTAG nets `671_EJTAG_TDI`, `671_EJTAG_TDO`,
`671_EJTAG_TMS`, `671_EJTAG_TCK`, and `671_EJTAG_TRST` to test points
`TP80`–`TP84`.

The 65"/75" boards (`715GE795`, `715GF129M`) show the `CN131` service port
and UART nets with `TP455`/`TP466` on page 128 and page 145; they do not show
the `TP80`–`TP84` test-point set in the extracted schematic text. The manual
does not document these as external connectors.

## 5. Other manual content

The manual includes:

- Service modes and remote sequences (SAM, factory mode, CSM), software
  upgrade methods, error codes, and panel set option tables.
- Power architecture and power trees for each SSB/PSU family.
- Full circuit diagrams for the SSB, PSU, LVDS/VBO, HDMI, tuner, WiFi/BT,
  USB, GPIO, bootstrap, and backlight sections.
- Bootstrap tables for `BS` pins, STBC/CPU boot source, eMMC bus width, and
  security boot.
- Mechanical cable dressing, panel removal, and styling sheets.

Keep the PDF local and cite the manual number and page when extracting more
facts.

## 6. Repo impact

- The lab recovery path in doc 71 and doc 48 is unchanged.
- `50PUS7810/12` gains a confirmed SSB, SoC, eMMC part, eMMC rails, and
  service-port location. The model rows and field reports link here.
- No eMMC or boot-area write is implied for any field unit.
