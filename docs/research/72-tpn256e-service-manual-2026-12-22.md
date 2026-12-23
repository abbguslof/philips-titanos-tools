# 72 — `TPN25.6E LA` service manual: field-unit hardware, service modes, and repair reference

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

## 1. Scope and verdict

This 176-page service manual covers the `TPN25.6E LA` chassis and includes
component-level circuit diagrams, PCB net names, eMMC schematics, power
trees, IC data sheets, service modes, software upgrade steps, panel option
codes, troubleshooting flowcharts, and mechanical procedures. It covers
`50PUS7810/12` from
[doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md) and
[doc 62](62-live-raw-emmc-at-rest-035-2026-12-14.md).

The manual stays local. This note is a working index and extracted service
reference; use the PDF for full component-level schematics and waveforms.

## 2. Document map

| Section | Pages | Contents |
| :--- | :---: | :--- |
| 1 | 4–6 | Product information, inputs, sound, multimedia, power |
| 2 | 7–12 | Safety, ESD, lead-free soldering, BOM identification, abbreviations |
| 3 | 13–29 | Cable dressing, assembly and panel removal |
| 4 | 30–33 | SAM, Factory mode, CSM |
| 5 | 34–39 | `.pkg`/`.upg` upgrade, error buffer, panel set option codes |
| 6 | 40–44 | Troubleshooting flowcharts |
| 7 | 45–46 | Block diagram, power architecture and power tree |
| 8 | 47–48 | IC data sheets (`NT72690TBG-8C/W`, `AD82088-QG24NRR`) |
| 9.1–9.6 | 49–72 | PSU circuit diagrams (`715GD449`, `715GC965`, `715GD524`, `715GD700`, `715GD580`, `715GC745`) |
| 9.7–9.10 | 73–154 | SSB circuit diagrams (`715GF101C`, `715GF061C`, `715GE795`, `715GF129M`) |
| 10 | 155–173 | Styling sheets |
| 11 | 174–176 | Dismantling procedure for specific handling parts |

## 3. Model coverage and key specifications

The cover lists the following models for `TPN25.6E LA` on the `NT72690`
platform:

```text
43PUS7000/12  50PUS8510/12  65PUS8050/62
43PUS7200/12  50PUS8550/12  65PUS8200/12
43PUS7800/05  50PUS8560/12  65PUS8500/12
43PUS7800/12  55PUS7000/12  65PUS8500/62
43PUS7800/62  55PUS7200/12  65PUS8510/12
43PUS7810/12  55PUS7800/05  65PUS8550/12
43PUS8050/62  55PUS7800/12  65PUS8560/12
43PUS8200/12  55PUS7800/62  65PUS8600/12
43PUS8500/05  55PUS7810/12  75PUS7000/12
43PUS8500/12  55PUS8050/62  75PUS7800/12
43PUS8510/12  55PUS8200/12  75PUS7810/12
43PUS8550/12  55PUS8500/05  75PUS8500/12
43PUS8560/12  55PUS8500/12  75PUS8510/12
43PUS8600/12  55PUS8500/62  85PUD8209/43
50PUS7000/12  55PUS8510/12  85PUS8500/12
50PUS7800/05  55PUS8550/12  85PUS8510/12
50PUS7800/12  55PUS8560/12
50PUS7800/62  55PUS8600/12
50PUS7810/12  65PUS7000/12
50PUS8050/62  65PUS7200/12
50PUS8500/05  65PUS7800/12
50PUS8500/12  65PUS7800/62
50PUS8500/62  65PUS7810/12
```

Key specifications from section 1:

- **Panel:** 42"/43"/48"/50"/55"/65"/75"/77"/85" class, 3840 × 2160.
- **Reception:** DVB-T/T2, DVB-C QAM, DVB-S/S2; analogue PAL/SECAM. Aerial
  75 Ω IEC75, satellite 950–2150 MHz, 25–65 dBm, DiSEqC 1.0, 1–4 LNBs,
  14/18 V and 22 kHz, LNB current 300 mA max.
- **Video input:** up to 3840 × 2160p at 24/25/30/50/60 Hz; VRR 1080p,
  1440p and 2160p up to 48–60 Hz in Optimal (Auto Game) mode. HDMI inputs
  are UHD/HDR; HDMI 1 supports ARC/eARC.
- **Connectivity:** CI+/CAM, USB 2.0 ×2 (varies by size), 3.5 mm headphone
  jack, optical audio out, RJ45 Ethernet, dual-band Wi-Fi 802.11ac,
  Bluetooth 5.2, satellite tuner, antenna.
- **Audio:** 20 W RMS, Dolby MS12 V2.6, Dolby Atmos, DTS:X, surround
  virtualizer, bass/dialogue/volume processing, AI sound.
- **Media:** USB file systems FAT and NTFS; video AVI/MKV/HEVC/H.264/MPEG/
  VP9/AV1; audio MP3/WAV/AAC/FLAC; subtitles SRT/SMI/SSA/SUB/ASS/TXT.
- **Power:** AC 100–240 V; ambient 5–35 °C.

## 4. Safety, ESD, and BOM identification

- Connect the set to mains through an isolation transformer rated above
  800 VA. Replace safety components only with identical parts.
- After repair, verify cable routing and clamps, mains lead insulation and
  strain relief, and cabinet condition. With the mains plug wired and the
  switch on (cord unplugged), measure mains-plug-pin to tuner-shield/aerial
  ground: the manual specifies **4.5–12 MΩ**.
- All ICs and semiconductors are ESD-sensitive. Use a resistive wristband
  at chassis potential and keep tools and components at the same potential.
  Never replace modules while the set is powered. Use plastic alignment
  tools.
- Lead-free soldering: tips at 360–380 °C, solder joint heating about 4 s,
  never above 400 °C; avoid mixing leaded and lead-free solder.
- **BOM/design variant:** the third digit of the 14-digit serial number
  identifies the BOM (1–9 and A–Z, 35 possible values). The same CTN can
  use different displays or parts, so check this digit before ordering
  spares.
- Measure voltages and waveforms against chassis/tuner ground or hot
  ground as appropriate. The diagrams show indicative values measured in
  Service Default Mode with a colour-bar signal, stereo sound at 3 kHz
  left / 1 kHz right, and PAL 475.25 MHz or NTSC 61.25 MHz channel 3
  picture carrier.

## 5. Service modes

The manual documents SAM, Factory mode, and CSM. New remotes label the old
`MENU` key as `HOME` or a house icon. Do not let the on-screen menu time out
while entering a sequence.

### 5.1 Service Alignment Mode (SAM)

- **Enter:** press `062596`, then `INFO/OK`; or use ComPair.
- **Display:** `SAM` appears in the upper right corner. Items include
  System Information (operation hours, main software ID, error buffer,
  option codes OP1–OP4), Clear Codes, Options, Alignments, NVM Editor,
  Upload to USB, Download from USB, Initialized NVM, BT pairing tables, and
  Dealer Options.
- **Navigate:** UP/DOWN selects; LEFT/RIGHT toggles or changes values.
- **NVM Editor:** shows Type Number, Production Number, and 18AC of SSB,
  PSU, and Display parts; UP/DOWN edits the values.
- **Store/exit:** leave top-level SAM with POWER to store changes; RGB
  align values need the separate STORE button. Exit via standby or remote
  sequence `00`. A mains interruption exits SAM but does not clear the
  error buffer.

### 5.2 Factory mode

- **Enter:** from `MENU/HOME`, press `1999`, then `Back/Return`.
- **Use:** extended alignments, Panel ID and Tuner ID, error-buffer clear,
  test patterns, PBS password reset, and factory settings.
- **Exit:** select `EXIT_FACTORY` and press OK. Mains interruption or
  standby exits but does not clear the error buffer.

### 5.3 Customer Service Mode (CSM)

- **Enter:** press `123654` with no user menu on screen.
- **Read-only:** shows Set type, Production code, option code 1–4, current
  main software, standby software, eUM version, Panel Code, NVM Version,
  Flash ID, PQ Version, DEMO Version, and OLED firmware/JB/TCON fields.
  Line numbers make the screen language-independent. LEFT/RIGHT scrolls.
- **Exit:** `MENU/HOME`, POWER on the remote, or POWER on the set.

### 5.4 Error buffer

- The last five errors are stored in NVM and shown in SAM/CSM. Errors shift
  left as new errors arrive; the newest error is on the left. Example:
  `ERROR: 000 000 000 000 000` means no errors; `034 013 000 000 000`
  means code 13 was first and code 34 is newest. Layer 2 errors point to
  the SSB and can also be read as LED blink codes when CSM is active.
- **Clear:** CLEAR in SAM or Factory mode; remote `062599` then OK; or
  automatically after 50 hours without a change. Disconnecting mains from
  SAM does not clear the buffer.
- The printed error table is shared with older chassis and includes legacy
  device names (`MT5593`, `TAS5760`, `Si2151`, `TSL2571`, etc.) that do not
  match this `NT72690` board. Use the buffer mechanism and clear commands,
  but verify the code mapping against the live set or firmware before
  replacing a part. The printed Layer 2 rows are:

| Description | Layer 2 error |
| :--- | :---: |
| **I2C buses** | |
| DSP bus (00) | 11 |
| AMP bus (01) | 12 |
| SSB bus (0F) | 13 |
| BE bus (3F) | 14 |
| FE bus (2F) | 17 |
| DISP bus (30) | 18 |
| AMBI bus (31) | 19 |
| SOC does not boot (HW cause) | 15 |
| **Supply related** | |
| 12V | 16 |
| **SSB** | |
| I2C switch (SSB bus) | 24 |
| I2C switch (BE bus) | 25 |
| Channel decoder | 27 |
| Boston (HDMI 2.2) | 29 |
| LNB controller | 31 |
| Tuner | 34 |
| Tuner S2 | 36 |
| Class-D 3 (DSP bus) | 35 |
| Audio DSP | 36 |
| Class-D 1 | 37 |
| DSP EEPROM | 38 |
| Class-D 2 | 39 |
| Temperature sensor SSB | 42 |
| Light sensor | 43 |
| B&O signal board | 44 |
| HDD XFS repair | 45 |
| DSP does not boot (SW cause) | 52 |
| SOC does not boot (SW cause) | 53 |
| FRC | 61 |
| ASIC | 62 |
| Display | 63 |

## 6. Software upgrade

### 6.1 `.pkg` update

1. Rename the package to `upgrade_loader.pkg`.
2. Use a FAT USB stick (manual says 1–8 GB) and copy the file to the root.
3. Switch the TV off, insert the stick in a USB 2.0 port (the USB 3.0 port
   may not be detected), then switch the TV on.
4. The TV detects the stick and shows the update prompt. It restarts
   automatically when done. Remove the stick and check the version in CSM or
   Factory mode.

### 6.2 `.upg` update

1. Rename the file to `autorun.upg` and copy it to the root of a FAT USB
   stick (1–8 GB).
2. Switch on the TV, insert the stick in a USB 2.0 port.
3. Open Settings → Search for update → USB → Identify → select the file →
   Done → Start → Update.
4. The TV restarts when finished. Check the software version with `123654`
   (CSM).
5. Do not unplug the USB stick or AC power before the update finishes.

## 7. Set option code and panel table

Press `062598`, then `MENU`, then the three-digit code `xxx`, and restart
immediately after resetting the Display Code. The manual labels the numeric
column `Panel ID`; the procedure refers to it as `Set Option Code`.

| Model | Panel type / code | Set option code | DV |
| :--- | :--- | :---: | :---: |
| `43PUS7000/12` | `TPT430WR-QUBF70.K SNWPDE` | 47 | FZ1 |
| `43PUS7200/12` | `TPT430WR-QUBF70.K SNWPDD` | 7 | FZ1 |
| `43PUS7800/12` | `TPT430WR-QVN04.U SB0B` | 16 | FZ1 |
| `43PUS7810/12` | `TPT430WR-QVN04.U SB0B` | 16 | FZ1 |
| `43PUS8500/12` | `TPT430WR-QVN04.U SB0A` | 30 | FZ1 |
| `43PUS8510/12` | `TPT430WR-QVN04.U SB0A` | 30 | FZ1 |
| `43PUS8600/12` | `TPT430WR-J1Q01.N SD2BW` | 36 | FZ1 |
| `50PUS7000/12` | `TPT500WR-QUBF20.K STMPC` | 48 | FZ1 |
| `50PUS7800/12` | `TPT500WR-QVN04.U S1B2B` | 17 | FZ1 |
| `50PUS7810/12` | `TPT500WR-QVN04.U S1B2B` | 17 | FZ1 |
| `50PUS8500/12` | `TPT500WR-QVN04.U S1B2C` | 31 | FZ1 |
| `50PUS8510/12` | `TPT500WR-QVN04.U S1B2C` | 31 | FZ1 |
| `55PUS7000/12` | `TPT550WR-QVN10.U SBB0AR` | 49 | FZ1 |
| `55PUS7200/12` | `TPT550WR-QUBF21.K STMP0C` | 8 | FZ1 |
| `55PUS7800/12` | `TPT550WR-QVN10.U SBB0P` | 18 | FZ1 |
| `55PUS7810/12` | `TPT550WR-QVN10.U SBB0P` | 18 | FZ1 |
| `55PUS8500/12` | `TPT550WR-QVN10.U SBB0N` | 32 | FZ1 |
| `55PUS8510/12` | `TPT550WR-QVN10.U SBB0N` | 32 | FZ1 |
| `55PUS8600/12` | `TPT550WR-QVN10.U SBB0BW` | 37 | FZ1 |
| `65PUS7000/12` | `TPT650WR-QUBF72.K NWPN` | 50 | FZ1 |
| `65PUS7200/12` | `TPT650WR-QUBF72.K NWPL` | 9 | FZ1 |
| `65PUS7800/12` | `TPT650WR-QUBF72.K NWPK` | 19 | FZ1 |
| `65PUS7810/12` | `TPT650WR-QUBF72.K NWPK` | 19 | FZ1 |
| `65PUS8500/12` | `TPT650WR-QVN07.U S02B` | 33 | FZ1 |
| `65PUS8510/12` | `TPT650WR-QVN07.U S02B` | 33 | FZ1 |
| `65PUS8600/12` | `TPT650WR-QUBF71.K NWPAA` | 38 | FZ1 |
| `75PUS7000/12` | `TPT750WR-QUBF92.K 9WPV` | 51 | FZ1 |
| `75PUS7800/12` | `TPT750WR-QUBF92.K 9WPQ` | 20 | FZ1 |
| `75PUS7810/12` | `TPT750WR-QUBF92.K 9WPQ` | 20 | FZ1 |
| `75PUS8500/12` | `TPT750WR-QUBF92.K 9WPR` | 34 | FZ1 |
| `75PUS8510/12` | `TPT750WR-QUBF92.K 9WPR` | 34 | FZ1 |
| `85PUS8500/12` | `TPT850WR-QVN04.U S101B` | 35 | FZ1 |
| `85PUS8510/12` | `TPT850WR-QVN04.U S101B` | 35 | FZ1 |

## 8. Troubleshooting flowcharts

- **Picture-related (p. 40):** check backlight, then Smart/menu function and
  signal. Backlight off points to PSU/SSB or panel; no signal points to
  SSB + LVDS + panel or RAM; check software version, update, intermittent
  history, and photo evidence before deciding on PSU, panel, SSB, or
  software repair.
- **Audio/sound (p. 41):** check mute, external device, source and speaker
  path; try factory reset; check PSU/SSB/speaker and software update.
- **System related (p. 42):** check SMM/SCC availability, boot, software
  update, network, and smart functions. The manual lists 20 system symptoms:
  permanent/intermittent reboot, dead set, blinking LED, freezes, slow UI,
  self power on/off, stuck in standby or PHILIPS/Android logo, CAM
  recognition/authentication/other issues, IP/BC EPG and PVR issues,
  EDFU issues, and missing UI features. Intermittent faults are judged by
  whether AC/DC power cycle or changing source clears the symptom.

## 9. Electrical architecture, SSB map, and PSU map

The `NT72690` platform uses a 12 V main supply and separate `STBC` standby
domain. The power architecture pages show main filter/PFC, 12 V and 12 V_A
rails, platform power, audio amp, LVDS/panel power, and control signals
`DIM`, `ON/OFF`, and `PS_ON`. The schematics carry `+12V_SSB`, `STBC5V`,
`STBC3V3`, `MAIN5V`, `MAIN3V3`, `MAIN2V5`, `MAIN1V8`, `MAIN0V9`,
`DDR1V2`, `eMMC3V3`, `V_EMMC` (1.8 V), `BKLTPWR`, `BL_DIG_DIM`,
`PANEL_VCC`, and the LNB rails.

| SSB | Coverage | Type | SoC | eMMC at `U408` | Pages |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `715GF101C` | 43" 7200/78x0/8200 series | SSB + integrated PSU | `NT72690TBG-8C/W` | Samsung `KLM8G1GETF-B041`, 8 GB FBGA-153 | 73–93 |
| `715GF061C` | 43"/50"/55" 85x0 & 8600, 50"/55" 7800 series | SSB + integrated PSU | `NT72690TBG-8C/W` | Samsung `KLM8G1GETF-B041`, 8 GB FBGA-153 | 94–113 |
| `715GE795` | 65" 7200/78x0/8200/85x0, 75" 78x0 series | SSB | `NT72690TBG-8T/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 114–130 |
| `715GF129M` | 75" 85x0 series | SSB | `NT72690TBG-8T/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 131–154 |

`50PUS7810/12` uses the `715GF061C` section. Page 39 lists its panel
`TPT500WR-QVN04.U` / `S1B2B` and set option code `17`.

| PSU | Coverage | Pages |
| :--- | :--- | :---: |
| `715GD449` | 55" 8600 series | 49–52 |
| `715GC965` | 65" 7000/7200/78x0/8200/85x0 and 75" 7000 | 53–56 |
| `715GD524` | 75" 78x0/85x0 | 57–60 |
| `715GD700` | 85" 85x0 | 61–64 |
| `715GD580` | 43" 8600 | 65–68 |
| `715GC745` | 65" 8600 | 69–72 |

## 10. Key ICs and functional blocks

- **Scaler/SoC:** `NT72690TBG-8C/W` on `715GF101C`/`715GF061C`;
  `NT72690TBG-8T/S` on `715GE795`/`715GF129M`.
- **eMMC:** `U408` Samsung `KLM8G1GETF-B041` 8 GB on the 43–55" SSBs;
  `KLM4G1FETE-B041` 4 GB on the 65–75" SSBs.
- **Audio:** `AD82088-QG24NRR` / `AD82088D-QG24NR` E-TSSOP-24 audio
  amplifier (`U601` in the IC data sheet).
- **RF/tuner/LNB:** `CXD6866AER` tuner and `MP8124GD` LNB controller.
- **USB:** `GL852G-OHY50` USB 2.0 hub (plus `GL852G-OHY60` variant in the
  schematic set).
- **Power:** PFC/LLC controllers include `LD7591T`/`LD7593`, `SSC3S927`,
  `R2A20132S`, and `PF7904` LED driver; integrated PSU sheets use
  `SSC4S913` on `715GF061C`.
- **Panel path:** `VB1`/LVDS output, TCON, and on `715GF129M` the
  `NT353-17` VX1 bridge sheets (pages 148–154).

## 11. Circuit sheet index

| Sheet | Block | Page |
| :--- | :--- | :---: |
| `9-1-1` | 715GD449 PSU AC input | 49 |
| `9-1-2` | 715GD449 PSU PFC with LD7593 | 50 |
| `9-1-3` | 715GD449 PSU Main Power | 51 |
| `9-1-4` | 715GD449 PSU LED | 52 |
| `9-2-1` | 715GC965 PSU AC Input | 53 |
| `9-2-2` | 715GC965 PSU PFC with LD7593 | 54 |
| `9-2-3` | 715GC965 PSU Main Power | 55 |
| `9-2-4` | 715GC965 PSU LED | 56 |
| `9-3-1` | 715GD524 PSU AC Input | 57 |
| `9-3-2` | 715GD524 PSU PFC with LD7591T | 58 |
| `9-3-3` | 715GD524 PSU LLC with SSC3S927 | 59 |
| `9-3-4` | 715GD524 PSU Driver with PF7904 | 60 |
| `9-4-1` | 715GD700 PSU AC_input | 61 |
| `9-4-2` | 715GD700 PSU PFC_R2A20132S | 62 |
| `9-4-3` | 715GD700 PSU LLC_SSC3S927 | 63 |
| `9-4-4` | 715GD700 PSU Boost_PF7904 | 64 |
| `9-5-1` | 715GD580 PSU AC Input | 65 |
| `9-5-2` | 715GD580 PSU PFC with LD7593DA | 66 |
| `9-5-3` | 715GD580 PSU Main Power | 67 |
| `9-5-4` | 715GD580 PSU LED | 68 |
| `9-6-1` | 715GC745 PSU AC_input | 69 |
| `9-6-2` | 715GC745 PSU PFC with LD7591T | 70 |
| `9-6-3` | 715GC745 PSU LLC with SSC3S927 | 71 |
| `9-6-4` | 715GC745 PSU Driver with PF7904 | 72 |
| `9-7-1` | 715GF101C SSB System POWER | 73 |
| `9-7-2` | 715GF101C SSB SOC_POWER | 74 |
| `9-7-3` | 715GF101C SSB STBC / eMMC / ETH | 75 |
| `9-7-4` | 715GF101C SSB DDR4_M | 76 |
| `9-7-5` | 715GF101C SSB DDR_control | 77 |
| `9-7-6` | 715GF101C SSB YPbPr / CVBS | 78 |
| `9-7-7` | 715GF101C SSB AUDIO AMP | 79 |
| `9-7-8` | 715GF101C SSB HP/ SPDIF / UART | 80 |
| `9-7-9` | 715GF101C SSB VB1 LVDS OUTPUT | 81 |
| `9-7-10` | 715GF101C SSB HDMI | 82 |
| `9-7-11` | 715GF101C SSB TUNER | 83 |
| `9-7-12` | 715GF101C SSB LNB MP8124GD | 84 |
| `9-7-13` | 715GF101C SSB Internal CI | 85 |
| `9-7-14` | 715GF101C SSB WIFI_BT | 86 |
| `9-7-15` | 715GF101C SSB USB/GPIO | 87 |
| `9-7-16` | 715GF101C SSB Bootstrap | 88 |
| `9-7-17` | 715GF101C SSB IR_KEY_AMBILIGHT | 89 |
| `9-7-18` | 715GF101C SSB Input stage | 90 |
| `9-7-19` | 715GF101C SSB PFC with LD7591T | 91 |
| `9-7-20` | 715GF101C SSB Main power stage | 92 |
| `9-7-21` | 715GF101C SSB BL power stage | 93 |
| `9-8-1` | 715GF061C SSB System POWER | 94 |
| `9-8-2` | 715GF061C SSB SOC_POWER | 95 |
| `9-8-3` | 715GF061C SSB STBC / eMMC / ETH | 96 |
| `9-8-4` | 715GF061C SSB DDR4_M | 97 |
| `9-8-5` | 715GF061C SSB DDR_control | 98 |
| `9-8-6` | 715GF061C SSB YPbPr / CVBS | 99 |
| `9-8-7` | 715GF061C SSB AUDIO AMP | 100 |
| `9-8-8` | 715GF061C SSB HP/ SPDIF / UART | 101 |
| `9-8-9` | 715GF061C SSB VB1 OUTPUT | 102 |
| `9-8-10` | 715GF061C SSB HDMI | 103 |
| `9-8-11` | 715GF061C SSB TUNER | 104 |
| `9-8-12` | 715GF061C SSB LNB MP8124GD | 105 |
| `9-8-13` | 715GF061C SSB Internal CI | 106 |
| `9-8-14` | 715GF061C SSB WIFI_BT | 107 |
| `9-8-15` | 715GF061C SSB USB/GPIO | 108 |
| `9-8-16` | 715GF061C SSB Bootstrap | 109 |
| `9-8-17` | 715GF061C SSB IR_KEY_AMBILIGHT | 110 |
| `9-8-18` | 715GF061C SSB Input stage | 111 |
| `9-8-19` | 715GF061C SSB SSC4S913 PFC & LLC | 112 |
| `9-8-20` | 715GF061C SSB BL power stage | 113 |
| `9-9-1` | 715GE795 SSB System POWER | 114 |
| `9-9-2` | 715GE795 SSB SOC_POWER | 115 |
| `9-9-3` | 715GE795 SSB STBC / eMMC / ETH | 116 |
| `9-9-4` | 715GE795 SSB DDR4_M | 117 |
| `9-9-5` | 715GE795 SSB DDR_control | 118 |
| `9-9-6` | 715GE795 SSB YPbPr / CVBS | 119 |
| `9-9-7` | 715GE795 SSB AUDIO AMP | 120 |
| `9-9-8` | 715GE795 SSB HP/ SPDIF / UART | 121 |
| `9-9-9` | 715GE795 SSB VB1 LVDS OUTPUT | 122 |
| `9-9-10` | 715GE795 SSB HDMI | 123 |
| `9-9-11` | 715GE795 SSB TUNER | 124 |
| `9-9-12` | 715GE795 SSB LNB MP8124GD | 125 |
| `9-9-13` | 715GE795 SSB Internal CI | 126 |
| `9-9-14` | 715GE795 SSB WIFI_BT 6-in-1 & FarFieldMic | 127 |
| `9-9-15` | 715GE795 SSB USB/GPIO | 128 |
| `9-9-16` | 715GE795 SSB Bootstrap | 129 |
| `9-9-17` | 715GE795 SSB AMBILIGHT | 130 |
| `9-10-1` | 715GF129M SSB System POWER | 131 |
| `9-10-2` | 715GF129M SSB SOC_POWER | 132 |
| `9-10-3` | 715GF129M SSB STBC / eMMC / ETH | 133 |
| `9-10-4` | 715GF129M SSB DDR4_M | 134 |
| `9-10-5` | 715GF129M SSB DDR_control | 135 |
| `9-10-6` | 715GF129M SSB YPbPr / CVBS | 136 |
| `9-10-7` | 715GF129M SSB AUDIO AMP | 137 |
| `9-10-8` | 715GF129M SSB HP/ SPDIF / UART | 138 |
| `9-10-9` | 715GF129M SSB VB1 LVDS OUTPUT | 139 |
| `9-10-10` | 715GF129M SSB HDMI | 140 |
| `9-10-11` | 715GF129M SSB TUNER | 141 |
| `9-10-12` | 715GF129M SSB LNB MP8124GD | 142 |
| `9-10-13` | 715GF129M SSB Internal CI | 143 |
| `9-10-14` | 715GF129M SSB WIFI_BT | 144 |
| `9-10-15` | 715GF129M SSB USB/GPIO | 145 |
| `9-10-16` | 715GF129M SSB Bootstrap | 146 |
| `9-10-17` | 715GF129M SSB AMBILIGHT | 147 |
| `9-10-18` | 715GF129M SSB NT353-17_SYSTEM_POWER | 148 |
| `9-10-19` | 715GF129M SSB NT353-17 DDR IF | 149 |
| `9-10-20` | 715GF129M SSB NT353-17 VX1 RX | 150 |
| `9-10-21` | 715GF129M SSB NT353-17 VX1 TX | 151 |
| `9-10-22` | 715GF129M SSB NT353-17 GPIO | 152 |
| `9-10-23` | 715GF129M SSB NT353-17 SYSTEM | 153 |
| `9-10-24` | 715GF129M SSB NT353-17 POWER/ GND | 154 |

## 12. Service port, EJTAG, and eMMC details

### 12.1 `CN131` service port

The `SERVICE PORT` connector `CN131` is a 5-pin connector. On the
`715GF101C`/`715GF061C` sheets (pages 87 and 108) and the 65"/75" sheets
(pages 128 and 145, marked `Side`), the verified UART pins are:

- Pin 1: `UART_B_TX`, through `R123` 100 Ω.
- Pin 3: `UART_B_RX`, through `R124` 100 Ω.
- Pin 5: GND.
- `R4102`/`R4103` pull `UART_B_TX`/`UART_B_RX` to `MAIN3V3` with 4.7 kΩ.
- `ZD701`/`ZD702` ESD diodes are marked NC; test points `TP455`/`TP466`
  are on the UART lines on the 65"/75" sheets.
- The TPN25 sheets also carry `ADC_TX`/`ADC_RX` test points near `CN131`
  on the 43–55" boards and `TP2`/`TP` pads near the side connector on the
  65"/75" boards. Treat those as unverified until measured.

### 12.2 EJTAG test points

On `715GF101C` and `715GF061C` (pages 87 and 108), the SoC EJTAG pins are
brought to test points:

| SoC ball | Signal | Test point |
| :--- | :--- | :---: |
| K18 | `671_EJTAG_TMS` | `TP80` |
| J18 | `671_EJTAG_TCK` | `TP81` |
| J17 | `671_EJTAG_TDO` | `TP82` |
| K17 | `671_EJTAG_TDI` | `TP83` |
| K16 | `671_EJTAG_TRST` | `TP84` |

The manual does not document these as external connectors. The
[lab `SERV.U` measurements](07-hardware-serv-u.md) remain the separate
verified serial pinout.

### 12.3 eMMC schematic

`U408` uses `eMMC3V3` on `Vcc` and `V_EMMC` (1.8 V) on `Vccq`, an 8-bit
bus `eMMC_D0`–`eMMC_D7`, `eMMC_CMD`, and `eMMC_CLK` with `R4022` 33 Ω
series resistor. `EMMC_RST#`/`eMMC_RSTn` has a 4.7 kΩ pull-up `R4026` to
`V_EMMC`. `eMMC_DS` is routed and `TP4001`–`TP4003` are eMMC test points.
The key data balls are `A3`–`B6` for DAT0–DAT7, `M6` for CLK, and `M5` for
CMD. The full ball map is in the vendor schematic on pages 75, 96, 116,
and 133.

## 13. Bootstrap straps

The bootstrap sheets (pages 88, 109, 129, 146) define the `BS` pins. The
clearly printed values are:

| Strap | Function | Value |
| :--- | :--- | :--- |
| `BS1` | STBC boot strap option | 0 boot from STBC; 1 boot from CPU, bypass STBC |
| `BS2` | With `BS1=0`, bypass STBC MaskROM | 0 through STBC MaskROM; 1 bypass |
| `BS4,3` | Device boot source | 00 STBC SPI / CPU eMMC; 01 both eMMC; 10 both SPI; 11 reserved (same 00) |
| `BS9` | Security boot | 0 no security boot; 1 security boot |
| `BS13` | eMMC bus width | 0 8-bit; 1 4-bit |
| `BS15` | Boot mode ACK | 0 wait ACK; 1 do not wait ACK |
| `BS18` | eMMC clock switch | 0 26 MHz; 1 13 MHz |
| `BS19` | Internal NF/eMMC boot strap | 0 enable; 1 disable |
| `BS10` | SPI flash scramble | 0 disable; 1 enable |
| `BS11` | Turnkey security | 0 disable; 1 enable |
| `BS20` | NAND I/O | 0 disable; 1 enable |

The schematics show `BS3`, `BS8`, `BS9`, `BS15`, and `BS19` strapping
resistors tied to `STBC3V3`/ground through 10 kΩ parts. Verify the actual
board population before changing straps.

## 14. Mechanical and disassembly

- Cable dressing covers 7000, 7200, 7800, 8200, 85x0, and 8600 series by
  screen size on pages 13–24.
- **IR board** (7000/85x0/8600): unplug SSB connector, release clip and
  connector, remove IR lens/board from rear cover.
- **Stand:** remove fixing screws and lift stand bracket.
- **Rear cover:** disconnect mains first, remove all rear-cover screws,
  unplug the marked SSB connector and release cable clips, support the FFM
  module, lift cover slowly.
- **MIC board** (7200/8200): unplug SSB connector, release clip, remove
  IR lens and MIC board from rear cover.
- **SSB:** release LVDS connector clips, unplug all connectors, remove all
  screws, slide board out of side connector cover and lift from I/O bracket.
  The manual warns that screw positions are different and must be restored.
- **PSU:** unplug connectors, remove screws, lift PSU.
- **Speakers:** release cable tapes, unplug speaker connector, remove.
- **LCD panel:** remove SSB, PSU, stand, IR/LED, metal clamps and other
  metal parts, then lift panel from bezel.

## 15. Manual quirks and open items

- The error table is shared with older chassis and names devices that are
  not on the `NT72690` boards (`MT5593`, `TAS5760`, `Si2151`, `TSL2571`).
  Do not use it as a definitive part list without live verification.
- The `Panel ID` column in the 5.3 table is called `Set Option Code` in the
  procedure. Use the numeric column for the `062598` sequence.
- The manual does not document `CN131`/EJTAG as external connectors, does
  not give a boardview, and does not include a service recovery procedure
  for the boot chain.
- Board revision suffixes and the fitted BOM remain **OPEN** until read
  from the physical label.

## 16. Repo impact

- The lab recovery path in doc 71 and doc 48 is unchanged.
- `50PUS7810/12` gains a confirmed SSB, SoC, eMMC part, eMMC rails, service
  port, EJTAG test points, panel code, and service/upgrade procedures. The
  model rows, field reports, and hardware notes link here.
- No eMMC or boot-area write is implied for any field unit.
