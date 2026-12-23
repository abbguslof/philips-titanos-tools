# 73 — `TPN23.6E LA` service manuals: 2023 and 2024 editions, hardware, service modes, and repair reference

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

## 1. Scope and verdict

Both editions include component-level circuit diagrams, PCB net names, eMMC
schematics, power trees, IC data sheets, service modes, software upgrade
steps, panel option codes, troubleshooting flowcharts, and mechanical
procedures. They cover three field units already reported in this repo:

- `43PUS7608/12`: docs 34, 42, and 67.
- `55PUS8108/12`: doc 41.
- `70PUS8108/60`: doc 33.

The 2023 edition gives the SSB map, eMMC parts, supply rails, and `CN131`
service port. The 2024 edition resolves the 81x8 schematic question:
section 9.8 B (page 100, `715GD542M`) is assigned to the 81x8 series. The
2023 edition's `715GBC542M` heading refers to the 65" 76x7 series.

## 2. Document map: 2023 edition (`3122 785 21680`)

| Section | Pages | Contents |
| :--- | :---: | :--- |
| 1 | 3–4 | Product information, inputs, sound, multimedia, power |
| 2 | 5–10 | Safety, ESD, lead-free soldering, BOM identification, abbreviations |
| 3 | 11–28 | Cable dressing, assembly and panel removal |
| 4 | 29–32 | SAM, Factory mode, CSM |
| 5 | 33–39 | `.pkg`/`.upg` upgrade, error buffer, panel set option codes |
| 6 | 40–44 | Troubleshooting flowcharts |
| 7 | 45–48 | Block diagram, power architecture and power tree |
| 8 | 48–49 | IC data sheet (`NT72690TBG-8H/S`) |
| 9.1–9.5 | 50–69 | PSU circuit diagrams (`715G9856`, `715GD449`, `715GC965`, `715GD621`, `715GD524`) |
| 9.6–9.8 | 70–130 | SSB circuit diagrams (`715GC925C`, `715GBC542M`, `715GD514`) |
| 10 | 131–141 | Styling sheets |
| 11 | 142–145 | Dismantling procedure for specific handling parts |

The 2024 edition is a 157-page update. The reviewed copy's SHA-256 is
`b971f19b190b7907cdebbd46844328fedf8f000e49fa8e803c16276485112f4f`. Its
81x8 details appear in sections 9 and 12 below; the full page map was not
transcribed for the 2024 copy.

## 3. Model coverage and key specifications

The 2023 cover lists the following models for `TPN23.6E LA` on the `NT72690`
platform:

```text
55PUS7008/12  50PUS8108/60
65PUS7008/12  50PUS8108/62
43PUS7608/12  55PUS8108/12
43PUS7608/60  55PUS8108/60
43PUS7608/62  55PUS8108/62
50PUS7608/12  65PUS8108/12
50PUS7608/60  65PUS8108/62
50PUS7608/62  70PUS8108/12
55PUS7608/12  70PUS8108/60
55PUS7608/60  75PUS8108/12
55PUS7608/62  43PUS8118/12
65PUS7608/12  50PUS8118/12
75PUS7608/12  55PUS8118/12
43PUS8108/12  65PUS8118/12
43PUS8108/60  70PUS8118/12
43PUS8108/62  75PUS8118/12
```

The 2024 edition cover lists `55PUS8108/12`, `70PUS8108/60`, and the
`NT72690` platform (from PR #36).

Key specifications from section 1:

- **Panel:** 43"/50"/55"/65"/70"/75" class, 3840 × 2160.
- **Reception:** DVB-T/T2, DVB-C QAM, DVB-S/S2; analogue PAL/SECAM. Aerial
  75 Ω IEC75, satellite 950–2150 MHz, 25–65 dBm, DiSEqC 1.0, 1–4 LNBs,
  14/18 V and 22 kHz, LNB current 300 mA max.
- **Video input:** up to 3840 × 2160p at 24/25/30/50/60 Hz; VRR 1080p,
  1440p and 2160p up to 48–60 Hz in Optimal (Auto Game) mode. HDMI 1
  supports ARC/eARC; HDMI inputs are UHD/HDR.
- **Connectivity:** CI+/CAM, USB 2.0 ×2, 3.5 mm headphone jack, optical
  audio out, RJ45 Ethernet, dual-band Wi-Fi 802.11ac, Bluetooth 5.0,
  satellite tuner, antenna.
- **Audio:** 20 W RMS, Dolby MS12 V2.6, Dolby Atmos, DTS:X, surround
  virtualizer, bass/dialogue/volume processing, AI sound.
- **Media:** USB file systems FAT and NTFS; video AVI/MKV/HEVC/H.264/MPEG/
  WMV9/VC1/VP9; audio MP3/WAV/AAC/WMA/FLAC; subtitles SRT/SMI/SSA/SUB/ASS/TXT.
- **Power:** AC 220–240 V ±10%; ambient 5–35 °C.

## 4. Safety, ESD, and BOM identification

The 2023 edition uses the same repair safety rules as the `TPN25.6E` manual:
isolation transformer above 800 VA; mains-plug to tuner-shield/aerial ground
measurement **4.5–12 MΩ**; ESD wristband and same-potential tools; no live
module replacement; plastic alignment tools; lead-free tip 360–380 °C, joint
heating about 4 s, never above 400 °C; avoid mixing solder types.

**BOM/design variant:** the third digit of the 14-digit serial number
identifies the BOM (1–9 and A–Z, 35 values). The same CTN can use different
displays/parts, so check the serial before ordering spares.

## 5. Service modes

The manual documents SAM, Factory mode, and CSM. New remotes label `MENU`
as `HOME`/house icon. Do not let menus time out while entering a sequence.

### 5.1 Service Alignment Mode (SAM)

- **Enter:** `062596`, then `INFO/OK`; or ComPair.
- **Display:** `SAM` appears upper right. Items include System Information
  (operation hours, main software ID, error buffer, option codes OP1–OP4),
  Clear Codes, Options, Alignments, NVM Editor, Upload to USB, Download from
  USB, Initialized NVM, BT pairing tables, and Dealer Options.
- **Navigate/store/exit:** UP/DOWN selects, LEFT/RIGHT toggles; POWER stores
  except RGB align (use STORE); exit via standby or `00`. Mains interruption
  exits SAM without clearing the error buffer.
- **NVM Editor:** shows Type Number, Production Number, and 18AC for SSB,
  PSU, and Display parts.

### 5.2 Factory mode

- **Enter:** from `MENU/HOME`, press `1999`, then `Back/Return`.
- **Use:** extended alignments, Panel ID/Tuner ID, error-buffer clear, test
  patterns, PBS password reset. The 2023 menu example shows F/W VERSION,
  Board ID, PANEL_ID, DB COPY TV to USB, DB READ USB to TV, CLR_TEMP, and
  CLR_TEMP_R; newer software may show more items.
- **Exit:** select `EXIT_FACTORY` and press OK.

### 5.3 Customer Service Mode (CSM)

- **Enter:** `123654` with no user menu on screen.
- **Read-only:** shows Set type, Production code, option code 1–4, current
  main software, standby software, eUM version, Panel Code, NVM Version,
  Flash ID, PQ Version, DEMO Version, and OLED fields. LEFT/RIGHT scrolls.
- **Exit:** `MENU/HOME`, POWER on remote, or POWER on the set.

### 5.4 Error buffer

- Last five errors stored in NVM, newest on the left; example `034 013
  000 000 000` means 13 first and 34 newest. Read via SAM/CSM, or LED blink
  procedure when CSM is active and there is no picture. Layer 2 errors point
  to the SSB.
- **Clear:** CLEAR in SAM/Factory, remote `062599` then OK, or automatic
  after 50 hours unchanged. Mains disconnection from SAM does not clear it.
- The printed table is shared with older chassis and lists legacy devices
  (`MT5593`, `TAS5760`, `Si2151`, `TSL2571`, etc.) that do not match these
  `NT72690` boards. Use the buffer mechanism and verify code mapping on the
  live set before replacing parts. The printed Layer 2 rows are:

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

1. Rename the file to `upgrade_loader.pkg`.
2. Use a FAT USB stick (manual says 1–8 GB) and copy it to the root.
3. Switch the TV off, insert the stick in a USB 2.0 port (USB 3.0 may not
   be detected), then switch on.
4. The TV detects the stick, updates, and restarts. Remove the stick and
   check the version in CSM or Factory mode.

### 6.2 `.upg` update

1. Rename the file to `autorun.upg` and copy it to the root of a FAT USB
   stick (1–8 GB).
2. Switch on, insert the stick in a USB 2.0 port.
3. Settings → Search for update → USB → Identify → select file → Done →
   Start → Update. The TV restarts; verify with `123654` (CSM).
4. Do not unplug USB or AC power before completion.

## 7. Set option code and panel table

Press `062598`, then `MENU`, then the three-digit code `xxx`, and restart
immediately after resetting the Display Code. The table is from the 2023
edition:

| Model | Panel type / code | Set option code | Panel ID | DV |
| :--- | :--- | :---: | :---: | :---: |
| `24PHS6808/12` | `TPT240WH-J2P01.N SC1A` | 1 | 1 | FZ1 |
| `32PFS6908/05` | `TPT320WF-AT011.H S13J` | 8 | 4 | FZ1 |
| `32PFS6908/12` | `TPT320WF-AT011.H S13J` | 4 | 4 | FZ1 |
| `32PHS6008/12` | `TPT320WH-J9Q02.N SC1D` | 5 | 5 | FZ1 |
| `32PHS6808/05` | `TPT320WH-J9Q02.N SC1A` | 6 | 2 | FZ1 |
| `32PHS6808/12` | `TPT320WH-J9Q02.N SC1A` | 2 | 2 | FZ1 |
| `32PHS6808/60` | `TPT320WH-J9Q02.N SC1A` | 10 | 2 | UZ1 |
| `32PHS6808/62` | `TPT320WH-J9Q02.N SC1A` | 7 | 2 | YK1 |
| `43PFS6808/12` | `TPT430WF-AT0314.H S25Q` | 3 | 3 | FZ1 |
| `43PFS6808/60` | `TPT430WF-AT0314.H S25Q` | 11 | 3 | UZ1 |
| `43PFS6808/62` | `TPT430WF-AT0314.H S25Q` | 9 | 3 | YK1 |
| `43PUS7608/12` | `TPT430WR-QUBF70.K SNWPBX` | 1 | 16 | FZ1 |
| `43PUS7608/12` | `TPT430WR-QUBF70.K SNWPBX` | 1 | 16 | FZ2 |
| `43PUS7608/60` | `TPT430WR-QUBF70.K SNWPBX` | 8 | 16 | UZ1 |
| `43PUS7608/62` | `TPT430WR-QUBF70.K SNWPBX` | 11 | 16 | YK1 |
| `43PUS8108/12` | `TPT430WR-J1Q01.N SD2AY` | 7 | 29 | FZ1 |
| `43PUS8108/60` | `TPT430WR-J1Q01.N SD2AY` | 8 | 29 | UZ1 |
| `43PUS8108/62` | `TPT430WR-J1Q01.N SD2AY` | 12 | 29 | YK1 |
| `43PUS8118/12` | `TPT430WR-J1Q01.N SD2AY` | 16 | 29 | FZ1 |
| `50PUS7608/12` | `TPT500WR-DJ8Q01.N SF1D` | 2 | 17 | FZ1 |
| `50PUS7608/12` | `TPT500WR-DJ8Q01.N SF1D` | 2 | 17 | FZ2 |
| `50PUS7608/60` | `TPT500WR-DJ8Q01.N SF1D` | 9 | 17 | UZ1 |
| `50PUS7608/62` | `TPT500WR-DJ8Q01.N SF1D` | 12 | 17 | YK1 |
| `50PUS8108/12` | `TPT500WR-DJ7QE1.N SD2AE` | 2 | 22 | FZ1 |
| `50PUS8108/60` | `TPT500WR-DJ7QE1.N SD2AE` | 9 | 22 | UZ1 |
| `50PUS8108/62` | `TPT500WR-DJ7QE1.N SD2AE` | 13 | 22 | YK1 |
| `50PUS8118/12` | `TPT500WR-DJ7QE1.N SD2AE` | 17 | 22 | FZ1 |
| `55PUS7008/12` | `TPT550WR-QUBF70.K SNWPAK` | 6 | 27 | FZ1 |
| `55PUS7608/12` | `TPT550WR-QUBF70.K SNWPAA` | 3 | 18 | FZ1 |
| `55PUS7608/12` | `TPT550WR-QUBF70.K SNWPAA` | 3 | 18 | FZ2 |
| `55PUS7608/60` | `TPT550WR-QUBF70.K SNWPAA` | 10 | 18 | UZ1 |
| `55PUS7608/62` | `TPT550WR-QUBF70.K SNWPAA` | 13 | 18 | YK1 |
| `55PUS8108/12` | `TPT550WR-QUBF70.K SNWPAB` | 3 | 23 | FZ1 |
| `55PUS8108/60` | `TPT550WR-QUBF70.K SNWPAB` | 10 | 23 | UZ1 |
| `55PUS8108/62` | `TPT550WR-QUBF70.K SNWPAB` | 14 | 23 | YK1 |
| `55PUS8118/12` | `TPT550WR-QUBF70.K SNWPAB` | 18 | 23 | FZ1 |
| `65PUS7008/12` | `TPT650WR-GT011.H_S11C` | 7 | 28 | FZ1 |
| `65PUS7608/12` | `TPT650WR-GT011.H` | 4 | 19 | FZ1 |
| `65PUS8108/12` | `TPT650WR-QUBF70.K` | 4 | 24 | FZ1 |
| `65PUS8108/62` | `TPT650WR-QUBF70.K` | 15 | 24 | YK1 |
| `65PUS8118/12` | `TPT650WR-QUBF70.K` | 19 | 24 | FZ1 |
| `70PUS8108/12` | `TPT700WR-U2T01.D S04AD` | 5 | 25 | FZ1 |
| `70PUS8108/60` | `TPT700WR-U2T01.D S04AD` | 11 | 25 | UZ1 |
| `70PUS8118/12` | `TPT700WR-U2T01.D S04AD` | 20 | 25 | FZ1 |
| `75PUS7608/12` | `TPT750WR-QUBF91.K` | 5 | 20 | FZ1 |
| `75PUS8108/12` | `TPT750WR-QUBF91.K` | 6 | 26 | FZ1 |
| `75PUS8118/12` | `TPT750WR-QUBF91.K` | 21 | 26 | FZ1 |

## 8. Troubleshooting flowcharts

- **Picture-related (p. 40):** check backlight, Smart/menu and signal;
  backlight off points to PSU/SSB or panel; no signal points to SSB + LVDS
  + panel or RAM; check software version, update, intermittent history, and
  photo evidence before replacing PSU, panel, SSB, or software.
- **Audio/sound (p. 41):** check mute, external device, source and speaker
  path; try factory reset; check PSU/SSB/speaker and software.
- **System related (p. 42):** check SMM/SCC availability, boot, software,
  network, and smart functions. The 20 listed system symptoms are the same
  set as the TPN25.6E manual: permanent/intermittent reboot, dead set,
  blinking LED, freezes, slow UI, self power on/off, stuck in standby or
  PHILIPS/Android logo, CAM recognition/authentication/other issues, IP/BC
  EPG and PVR issues, EDFU issues, and missing UI features. Intermittent
  faults are judged by AC/DC power cycle or source switch.

## 9. Electrical architecture, SSB map, and PSU map

The 2023 power architecture page shows a 12 V main supply with main
filter/PFC, 12 V and 12 V_A, platform power, audio amp, LVDS/panel power,
and `DIM`, `ON/OFF`, `PS_ON` control. The schematics carry `+12V_SSB`,
`STBC5V`, `STBC3V3`, `MAIN5V`, `MAIN3V3`, `MAIN2V5`, `MAIN1V8`,
`MAIN0V9`, `DDR1V2`, `eMMC3V3`, `V_EMMC` (1.8 V), `BKLTPWR`,
`BL_DIG_DIM`, `PANEL_VCC`, and LNB rails.

| SSB | Coverage | SoC | eMMC at `U408` | Pages |
| :--- | :--- | :--- | :--- | :--- |
| `715GC925C` | 43"/50"/55" 7x08 series (includes `43PUS7608/12`) | `NT72690TBG-8H/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 71–73 |
| `715GBC542M` | 65" 76x7 series | `NT72690TBG-8H/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 91–93 |
| `715GD514` | 65" 7x08 and 75" 76x8 series | `NT72690TBG-8T/S` | Samsung `KLM4G1FETE-B041`, 4 GB FBGA-153 | 108–110 |

The 2024 edition adds the 81x8 schematic `715GD542M`: section 9.8 B,
page 100, shared with the 8008 and 8109 series; sheet 9-8-3 (page 102)
shows `NT72690TBG-8H/S` and Samsung `KLM4G1FETE-B041` 4 GB eMMC at `U408`.

| PSU | Coverage | Pages |
| :--- | :--- | :---: |
| `715G9856` | 43" 81x8 | 50–53 |
| `715GD449` | 55" 81x8 | 54–57 |
| `715GC965` | 65" 7x08 | 58–61 |
| `715GD621` | 65"/75" 81x8 | 62–65 |
| `715GD524` | 75" 7608 | 66–69 |

## 10. Key ICs and functional blocks

- **Scaler/SoC:** `NT72690TBG-8H/S` on `715GC925C`/`715GBC542M` and the
  2024 81x8 `715GD542M`; `NT72690TBG-8T/S` on `715GD514`.
- **eMMC:** `U408` Samsung `KLM4G1FETE-B041` 4 GB FBGA-153 in all three
  2023 SSB sections and the 2024 81x8 sheet.
- **Audio:** `AD82088-QG24NRR` E-TSSOP-24 (`U601` in the IC data sheet).
- **RF/tuner/LNB:** `CXD6866AER` tuner and `MP8124GD` LNB controller.
- **USB:** `GL852G-OHY50` USB 2.0 hub.
- **Power:** PFC/LLC controllers include `LD7593`, `LD7591T`, `SSC3S927`,
  `PF7904`; the 43" 81x8 PSU uses the `715G9856` sheets.
- **Panel path:** `VB1`/LVDS output and, on `715GD514`, the `NT353-17`
  VX1 bridge sheets (pages 125–131).

## 11. Circuit sheet index: 2023 edition

| Sheet | Block | Page |
| :--- | :--- | :---: |
| `9-1-1` | 715G9856 PSU AC Input | 51 |
| `9-1-2` | 715G9856 PSU PFC stage | 52 |
| `9-1-3` | 715G9856 PSU Main Power | 53 |
| `9-1-4` | 715G9856 PSU BL power | 54 |
| `9-2-1` | 715GD449 PSU AC input | 55 |
| `9-2-2` | 715GD449 PSU PFC with LD7593 | 56 |
| `9-2-3` | 715GD449 PSU Main Power | 57 |
| `9-2-4` | 715GD449 PSU LED | 58 |
| `9-3-1` | 715GC965 PSU AC Input | 59 |
| `9-3-2` | 715GC965 PSU PFC with LD7593 | 60 |
| `9-3-3` | 715GC965 PSU Main Power | 61 |
| `9-3-4` | 715GC965 PSU LED | 62 |
| `9-4-1` | 715GD621 PSU AC Input | 63 |
| `9-4-2` | 715GD621 PSU PFC with LD7591T | 64 |
| `9-4-3` | 715GD621 PSU LLC with SSC3S927 | 65 |
| `9-4-4` | 715GD621 PSU Driver with PF7904 | 66 |
| `9-5-1` | 715GD524 PSU AC Input | 67 |
| `9-5-2` | 715GD524 PSU PFC with LD7591T | 68 |
| `9-5-3` | 715GD524 PSU LLC with SSC3S927 | 69 |
| `9-5-4` | 715GD524 PSU Driver with PF7904 | 70 |
| `9-6-1` | 715GC925C SSB System POWER | 71 |
| `9-6-2` | 715GC925C SSB SOC_POWER | 72 |
| `9-6-3` | 715GC925C SSB STBC / eMMC / ETH | 73 |
| `9-6-4` | 715GC925C SSB DDR3x2 | 74 |
| `9-6-5` | 715GC925C SSB DDR_control | 75 |
| `9-6-6` | 715GC925C SSB YPbPr / CVBS | 76 |
| `9-6-7` | 715GC925C SSB AUDIO AMP | 77 |
| `9-6-8` | 715GC925C SSB HP/ SPDIF / UART | 78 |
| `9-6-9` | 715GC925C SSB VB1 LVDS OUTPUT | 79 |
| `9-6-10` | 715GC925C SSB HDMI | 80 |
| `9-6-11` | 715GC925C SSB TUNER | 81 |
| `9-6-12` | 715GC925C SSB LNB MP8124GD | 82 |
| `9-6-13` | 715GC925C SSB Internal CI | 83 |
| `9-6-14` | 715GC925C SSB WIFI_BT | 84 |
| `9-6-15` | 715GC925C SSB USB/GPIO | 85 |
| `9-6-16` | 715GC925C SSB Bootstrap | 86 |
| `9-6-17` | 715GC925C SSB IR_KEY_AMBILIGHT | 87 |
| `9-6-18` | 715GC925C SSB Input stage | 88 |
| `9-6-19` | 715GC925C SSB Main power stage | 89 |
| `9-6-20` | 715GC925C SSB BL power stage | 90 |
| `9-7-1` | 715GBC542M SSB System POWER | 91 |
| `9-7-2` | 715GBC542M SSB SOC_POWER | 92 |
| `9-7-3` | 715GBC542M SSB STBC / eMMC / ETH | 93 |
| `9-7-4` | 715GBC542M SSB DDR4_M | 94 |
| `9-7-5` | 715GBC542M SSB DDR_control | 95 |
| `9-7-6` | 715GBC542M SSB YPbPr / CVBS | 96 |
| `9-7-7` | 715GBC542M SSB AUDIO AMP | 97 |
| `9-7-8` | 715GBC542M SSB HP/ SPDIF / UART | 98 |
| `9-7-9` | 715GBC542M SSB VB1 OUTPUT | 99 |
| `9-7-10` | 715GBC542M SSB HDMI | 100 |
| `9-7-11` | 715GBC542M SSB TUNER | 101 |
| `9-7-12` | 715GBC542M SSB LNB MP8124GD | 102 |
| `9-7-13` | 715GBC542M SSB Internal CI | 103 |
| `9-7-14` | 715GBC542M SSB WIFI_BT_USB_HUB | 104 |
| `9-7-15` | 715GBC542M SSB USB/GPIO | 105 |
| `9-7-16` | 715GBC542M SSB Bootstrap | 106 |
| `9-7-17` | 715GBC542M SSB IR_KEY_AMBILIGHT | 107 |
| `9-8-1` | 715GD514 SSB System POWER | 108 |
| `9-8-2` | 715GD514 SSB SOC_POWER | 109 |
| `9-8-3` | 715GD514 SSB STBC / eMMC / ETH | 110 |
| `9-8-4` | 715GD514 SSB DDR4_M | 111 |
| `9-8-5` | 715GD514 SSB DDR_control | 112 |
| `9-8-6` | 715GD514 SSB YPbPr / CVBS | 113 |
| `9-8-7` | 715GD514 SSB AUDIO AMP | 114 |
| `9-8-8` | 715GD514 SSB HP/ SPDIF / UART | 115 |
| `9-8-9` | 715GD514 SSB VB1 LVDS OUTPUT | 116 |
| `9-8-10` | 715GD514 SSB HDMI | 117 |
| `9-8-11` | 715GD514 SSB TUNER | 118 |
| `9-8-12` | 715GD514 SSB LNB MP8124GD | 119 |
| `9-8-13` | 715GD514 SSB Internal CI | 120 |
| `9-8-14` | 715GD514 SSB IR_KEY & WIFI_BT | 121 |
| `9-8-15` | 715GD514 SSB USB/GPIO | 122 |
| `9-8-16` | 715GD514 SSB Bootstrap | 123 |
| `9-8-17` | 715GD514 SSB USB HUB_AMBILIGHT | 124 |
| `9-8-18` | 715GD514 SSB NT353-17_SYSTEM_POWER | 125 |
| `9-8-19` | 715GD514 SSB NT353-17 DDR IF | 126 |
| `9-8-20` | 715GD514 SSB NT353-17 VX1 RX | 127 |
| `9-8-21` | 715GD514 SSB NT353-17 VX1 TX | 128 |
| `9-8-22` | 715GD514 SSB NT353-17 GPIO | 129 |
| `9-8-23` | 715GD514 SSB NT353-17 SYSTEM | 130 |
| `9-8-24` | 715GD514 SSB NT353-17 POWER/ GND | 131 |

## 12. Service port, EJTAG, and eMMC details

### 12.1 `CN131` service port

On 2023 pages 85 (`715GC925C`), 105 (`715GBC542M`), and 122 (`715GD514`),
the `SERVICE PORT` is marked `Side` and uses a 5-pin `CN131` connector:

- Pin 1: `UART_B_TX`, through `R123` 100 Ω.
- Pin 3: `UART_B_RX`, through `R124` 100 Ω.
- Pin 5: GND.
- `R4102`/`R4103` pull the UART lines to `MAIN3V3` with 4.7 kΩ.
- Test points `TP455`/`TP466` are on the UART lines; `ZD701`/`ZD702`
  ESD diodes are marked NC.
- The 2024 edition sheet 9-8-15 (page 114) shows `CN131` as a side UART
  connector. **INFERRED:** it is a candidate for the external `SERV.U`
  socket on `55PUS8108/12`; the socket identity was not measured there.
  The measured lab `SERV.U` pinout in [doc 07](07-hardware-serv-u.md)
  remains separate.

### 12.2 EJTAG nets

The 2023 sheets show `671_EJTAG_TMS`, `671_EJTAG_TCK`, `671_EJTAG_TDO`,
`671_EJTAG_TDI`, and `671_EJTAG_TRST` with pull-ups `R4111`–`R4114`
(4.7 kΩ to `MAIN3V3`) and a 47 kΩ pull-down `R4101` on TRST. The manual
does not document an external JTAG connector. Page 110 (`715GD514`) also
shows a `BOOT_RECOVER` net near the bootstrap block; its function is not
described and is not tested.

### 12.3 eMMC schematic

`U408` uses `eMMC3V3` on `Vcc` and `V_EMMC` (1.8 V) on `Vccq`, an 8-bit
bus `eMMC_D0`–`eMMC_D7`, `eMMC_CMD`, and `eMMC_CLK` with `R4022` 33 Ω
series resistor. `EMMC_RST#`/`eMMC_RSTn` has a 4.7 kΩ pull-up `R4026` to
`V_EMMC`. `eMMC_DS` is routed and `TP4001`–`TP4003` are eMMC test points.
The key data balls are `A3`–`B6` for DAT0–DAT7, `M6` for CLK, and `M5` for
CMD. The full ball map is in the 2023 sheets on pages 73, 93, and 110 and
the 2024 sheet 9-8-3 on page 102.

## 13. Bootstrap straps

The bootstrap sheets (2023 pages 86, 106, 123) use the same `BS` pin
definitions as the TPN25.6E manual:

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
resistors tied to `STBC3V3`/ground through 10 kΩ parts. Verify actual board
population before changing straps.

## 14. Mechanical and disassembly

- Cable dressing covers 55"/65" 70x8, 43"/50"/55"/65"/75" 76x8, and
  43"/50"/55"/65"/70"/75" 81x8 series on pages 11–23.
- **IR board:** unplug SSB connector, release clip/connector, remove IR
  lens/board from rear cover. On PUS8xx8 the cover and Wi-Fi/IR/option
  board are released from the far-field voice module.
- **Stand:** remove fixing screws and lift bracket.
- **Rear cover:** disconnect mains, remove all screws, unplug marked SSB
  connector and release cable clips, lift cover slowly.
- **SSB:** release LVDS clips, unplug connectors, remove screws, slide out of
  side connector cover, lift from I/O bracket. Preserve screw positions.
- **PSU:** unplug connectors, remove screws, lift.
- **Speakers:** release tapes, unplug, remove.
- **Wi-Fi module:** unplug SSB connector and remove fixing screw; replace
  whole unit if defective.
- **LCD panel:** remove SSB, PSU, stand, IR/LED, metal clamps and other
  metal parts, then lift panel.

## 15. Manual quirks and open items

- **2023 81x8 gap:** the 2023 model list includes `55PUS8108/12` and
  `70PUS8108/60` but its SSB headings only cover 7x08, 76x7, and 76x8. The
  2024 edition resolves this with `715GD542M` section 9.8 B (p. 100).
- **Board-name discrepancy:** the 2023 `715GBC542M` heading is for the 65"
  76x7 series; the 2024 81x8 sheet is `715GD542M`. The `715GD542` value in
  the saved `55PUS8108/12` NVM occurs in a model template too, so the fitted
  board revision remains **OPEN** pending a physical label check.
- **Legacy error table:** the printed error table names `MT5593`, `TAS5760`,
  `Si2151`, and `TSL2571`, which do not match these `NT72690` boards. Use
  the buffer mechanism and verify the code on the live set.
- **Power-supply typo:** page 45 prints `Platform MT9970`; pages 47–49 and
  the schematics say `NT72690`. Treat `MT9970` as a copy-paste error.
- The manual does not document `CN131`/EJTAG as external connectors, does
  not give a boardview, and does not include a boot-chain recovery procedure.

## 16. Repo impact

- The lab recovery path in doc 71 and doc 48 is unchanged.
- `43PUS7608/12`, `55PUS8108/12`, and `70PUS8108/60` gain confirmed board
  families, SoC variants, eMMC parts, service-port locations, panel codes,
  and service/upgrade procedures. The 2024 edition provides the 81x8
  schematic reference. Model rows, field reports, and evidence notes link
  here.
- Fitted board revisions remain **OPEN**. No eMMC or boot-area write is
  implied for any field unit.
