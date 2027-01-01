# Changelog

## 0.4.31 - 2027-01-01

### Added

- [doc 75](docs/research/75-universal-track-plan-2027-01-01.md): plan for
  the universal track, the software-only path from root to a module carrier,
  Level 3.5 runtime primitives (each kernel patch guarded by
  `poke --expect`), a persistent overlay, and an end-to-end guide on field
  units. Each step passes on the lab TV before it goes into a release. It
  needs no
  programmer and no boot-area, `p9` or NFSB write. Each step has a gate. The
  note also records roadmap claims the repo does not support (an ATF
  signature-bypass bit, a CAN-bus factory write, RPC control of the boot
  flow), notes that docs 43–44 already answer the NFSB per-block question on
  the lab, and starts a per-firmware support matrix. Doc 25's ladder now
  marks Level 3.5 on field units as "lab first, then release". Status
  **PLAN**.
- `tools/deep_probe.py` adds read-only readiness commands (firmware string,
  `ndp_logo.ko` vermagic, kernel CFI and module-signing config, `libfwup`
  hash, persistence markers, free space) and opens the report with a
  **Readiness summary** table; the manifest carries the same fields. It now
  checks the SSH connection once and stops with a clear error, instead of
  timing out on every command when Dropbear is down. The parser handles the
  `FWVR` header and the unterminated `policyvers` output seen on a `TPN256E`
  `032` build, and it reports whether this firmware's hook file exists
  instead of trusting an old `root_boot.ready` marker. It reads the `FWVR`
  model after the binary header, strips control bytes from the report text
  (the raw files keep them), and adds a `boot-flag` command with `Root
  device` and `Boot flag (p9 DBFG 0x10)` summary rows. Six new tests cover
  the summary parser and the early stop.
- [Lab update evidence](evidence/deep/2027-01-01-lab-ota-032.md): an
  automatic network update moved the lab `55PUS8000/12` from
  `TPN256E_V056.002.236.191` to `TPN256E_V056.010.032.001`. The build boots
  slot 0 (`DBFG` `1`), holds a new XBoot in both boot areas, loads a new
  SELinux policy, and no longer reads `customer_env.sh`. The kernel and
  `ndp_logo.ko` are byte-identical. USB autoroot restored root, and a fresh
  backup was pulled over SSH with matching TV and local digests.
  `persist_root.sh` chose the `/swdl/telnet/telnetd` hook, kept the Dropbear
  block, and a USB-less cold boot brought back `:2323` and `:2222`. This
  verifies the `/swdl` hook on the lab; docs 12, 24, 25, 27, ADR 0003 and the
  model tables now say so. The 2026-11-20 carrier build loaded unchanged on
  `032`: probe, selftest and the `selinux_state` and `nfsb_verify` reads
  match 2026-12-14, and `rmmod` is clean. Only reads ran; the doc 75 matrix
  row for the lab on `032` moves to **VERIFIED** for the carrier, and doc 37
  and `STATE.md` record it.
- [Doc 48](docs/research/48-ab-switch-failure-2026-11-22.md) adds an offline
  `p9` comparison of the original board (slot 0 not bootable) and the
  replacement board on `032` (slot 0 boots). Only 190 bytes differ. The
  original board still holds a `UPFG` record, and its two slots carry the
  same 64-byte value after each NVHC table. On the replacement board, the
  first 32 bytes of that value differ per slot. The value is not a plain
  digest of the table. The note reads it as the slot license and the
  unfinished USB update as the cause of the brick (**INFERRED**), and gives
  the verified `p9` offset for a same-board comparison. Doc 46 points to
  it. `tools/boot_metadata.py` now finds `UPFG`, with one new test.
- `tools/carrier_ctl.py poke` reads the target before writing and takes
  `--expect HEX`; it refuses the write if the live bytes differ. It also
  fixes a bug: a partial last word was padded with zeros, so a 5-byte poke
  cleared the 3 kernel bytes after it. The tool now keeps those bytes, reads
  the result back, uses raw reads inside the carrier scratch buffer, and
  refuses a range that straddles the buffer. Seven tests cover the new paths.
- Wayland connection and output metadata for the `55PUS8108/12`
  (`TPN236E`, `236.006.169.001`) from a 28 December capture (PR #39). A
  prepared UID-0 probe connected to `/tmp/wayland-0`, and the socket peer
  matched the Weston process from the same boot. [Doc 41](docs/research/41-tpn236e-55pus8108-2026-11-21.md)
  and the [evidence index](evidence/tpn236e-55pus8108/README.md) record
  `wl_compositor` v4, `wl_shm` v1, `xdg_wm_base` v1, one `wl_output` v3, and
  a CURRENT mode of 1920 × 1080 at 60 Hz with scale 1 and transform 0. Access
  from an ordinary app, the stock loader search path, rendering, visible
  output and physical panel mapping remain **OPEN**.
- [doc 74](docs/research/74-tpn256e-55pus8500-62-root-swdl-persistence-2026-12-29.md):
  field report for the `55PUS8500/62` (`TPN256E`, `V056.010.035.001`, issue
  #40). USB autoroot gave a root shell on the first try. `persist_root.sh`
  chose the `/swdl` variant, and a USB-less cold boot opened `:2323` with a
  fresh-uptime `root_boot.log`; `customer_env.sh` is not sourced on this
  build. Also records the streaming-hash rule for an `nc` backup and a
  boot-time `iptables -m string` ad block that needs `-w 5` to avoid an
  `xtables` lock race. Status **REPORTED**; the maintainer has not
  reproduced it. The `/swdl` result is a second `TPN256E` report, so docs
  [12](docs/research/12-verified-findings-and-dead-ends.md),
  [24](docs/research/24-swdl-telnet-persistence-2026-11-11.md) and
  [27](docs/research/27-8450-portability.md) now point to it. Model tables,
  FAQ, `STATE.md`, research index and MkDocs nav include the new unit.
- Measured live process domains and ARM library metadata for the
  `55PUS8108/12` (`TPN236E`, `236.006.169.001`) from a 23 December capture
  (PR #38): [doc 41](docs/research/41-tpn236e-55pus8108-2026-11-21.md) records
  `framework-daemo` and `cmd_daemon` in `appmgr_t`, `nbrowser` in
  `nvtopera_t`, the `aarch64` kernel `4.19.261`, and three of seven matching
  ELF32 ARM library Build-IDs; the
  [evidence index](evidence/tpn236e-55pus8108/README.md) adds the capture
  hashes and the per-row matches. This resolves the framework-daemon runtime
  domain that doc 41 had listed **OPEN**.
- [doc 71](docs/research/71-spn256e-service-manual-2026-12-22.md): review of
  the 32-page `SPN25.6E LA` service manual (`VSM0001`, 2024-06-07) for the
  `55PUS8000/12` family. Confirms service chassis `SPN25.6E LA`, board
  `TPD.NT72690.PC762 (T)`, SoC `NT72690TBG-8C/S` (optional `/W`), 8 GB eMMC
  designator `UE1`, and the `1V8_EMMC` (`UL11`) and `3V3_EMMC` (`UD1`) rails.
  Records the manual's limits: no component-level schematics, eMMC pinout,
  eMMC part marking, or debug pin table. Also flags the page 20 `NT72564`
  SoC label as a copy-paste conflict with the rest of the manual. The vendor
  PDF is not committed.
- [doc 72](docs/research/72-tpn256e-service-manual-2026-12-22.md): review of
  the `TPN25.6E LA` (`3122 785 21970`, 2025-03-11) full service manual. Maps
  the field-unit SSBs and eMMC parts: `50PUS7810/12` uses `715GF061C` with
  `NT72690TBG-8C/W` and Samsung `KLM8G1GETF-B041` 8 GB eMMC. Records the
  `CN131` service port, EJTAG test points, and eMMC rails. The vendor PDF is
  not committed.
- [doc 73](docs/research/73-tpn236e-service-manuals-2026-12-23.md): review of
  the `TPN23.6E LA` 2023 (`3122 785 21680`) and 2024 (`3122 785 21878`)
  service manuals. Maps `43PUS7608/12`, `55PUS8108/12`, and `70PUS8108/60` to
  Samsung `KLM4G1FETE-B041` 4 GB eMMC and `NT72690TBG-8H/S`/`-8T/S`. The
  2024 edition assigns `715GD542M` to the 81x8 series (section 9.8 B, p. 100)
  and shows `CN131` as a side UART connector (sheet 9-8-15, p. 114); the
  external `SERV.U` identity remains **INFERRED**. Includes the review from
  PR #36 and keeps the 2023 65" 76x7 `715GBC542M` entry separate. The vendor
  PDFs are not committed.

### Changed

- `payloads/persist_root.sh` keeps local blocks on a reinstall. The new
  `root_boot.sh` marks a `# --- local blocks: begin/end ---` section; the
  installer copies that section, or the lines after the `sleep 5` delay in an
  older script, from the old script into the new one. It checks the merged
  script with `sh -n`, its line count and its last line, and saves the old
  one as `root_boot.sh.prev`. It refuses the merge, and leaves the old
  script in place, when a begin marker has no end marker or a legacy script
  has no BusyBox check after the delay. Before this, a reinstall after a
  firmware update would have deleted the Dropbear block. Eight new tests run
  the merge with the host `sh` and `awk`; the same function ran under the
  TV's BusyBox.
- [Recovery gate](docs/guides/recovery-gate.md): the SSH pull hashes the
  user area on the TV while it streams, through a FIFO, because the running
  system writes its data partitions and `/tmp` is only about 700 MiB. It
  also says to take a new backup after every firmware update, and marks the
  boot-selection section as original-board only. [Doc 74](docs/research/74-tpn256e-55pus8500-62-root-swdl-persistence-2026-12-29.md)
  adds the missing `mkfifo` to the reported `nc` pipeline.
- [Persistent root](docs/guides/persistent-root.md) adds an "After a
  firmware update" section and documents the local-blocks section and
  `root_boot.sh.prev`. Doc 23 and `payloads/root_boot.opt-block.sh` point
  to the markers.
- [Doc 48](docs/research/48-ab-switch-failure-2026-11-22.md) adds a
  follow-up: slot 0 boots on the replacement board after the network
  update, so the `lnikauth` failure is not a fixed property of slot 0. Doc
  46 points to it. The [doc 75](docs/research/75-universal-track-plan-2027-01-01.md)
  support matrix adds the lab on `032`.
- `STATE.md`, README, model support, site home and FAQ list the lab on
  `TPN256E_V056.010.032.001`, with `236.191` as the earlier build.
- `tools/pihole/blocklist.txt`: the Philips & Titan OS section is regrouped
  into telemetry, bidding, FAST/SSAI, and legacy NetTV/Vewd, with the
  launcher domains (`app.titanos.tv`, `eu.app.titanos.tv`, `titanos.tv`) left
  commented out. It adds `ads.titanos.tv`, `android-promo.titanos.tv` and
  `philips-beacons.xumo.com` from the #40 report, which are **REPORTED** and
  not verified by the maintainer. It also drops three broken entries: two
  truncated names (`d179kwmlpc4o47.cloudfront.ne`, `infolink.pavv.co.k`) and an
  SRV record name that is not a hostname. The list stays at 635 domains.
- [doc 67](docs/research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md)
  pitfall 1 moves from **INFERRED** to **VERIFIED (static)**: the #29 follow-up
  ran `sesearch` against the build's `policy.30` and showed `nvtopera_t` has no
  `execute` on `idtv_data_t` (so a bare apdat `WRAPPER` path can never be
  exec'd) but may exec `bin_t`/`shell_exec_t` (so the `exec /bin/sh <script>`
  form works, reading the script instead). Added the allow-rule snippets and
  the citation.
- [doc 49](docs/research/49-nt72690e-2026-selinux-exec-transition-2026-11-24.md)
  records that the exec-transition ladder reproduces live on the 2023 `NT72690`
  (`43PUS7608/12`, #29), and corrects how the final hop reads: it trades
  unconfined breadth for `create`/`unlink`/`rename` within `tpvopera_t`'s own
  directory, not a general privilege increase. The unconfined directory
  permission list now includes `search`, as ArgusLoom noted on #29.
- `STATE.md` field-unit row for the `55PUS8108/12` now carries the 23 December
  process domains, kernel version and ARM library Build-ID matches so the
  at-a-glance table matches doc 41.
- Fixed the README feature-table link to the U-Boot NVM reference; the anchor
  `#uboot-nvm-nvm_ubootdatdata` did not match the heading slug
  `#u-boot-nvm-nvm_ubootdatdata` and landed at the top of the page.
- README, model support, `STATE.md`, the
  [recovery gate](docs/guides/recovery-gate.md), and
  [recovery engineering](docs/research/26-recovery-engineering.md) now carry
  the service manual's confirmed board/SoC values and eMMC `UE1` power rails,
  while keeping ISP pinout recovery **OPEN**.
- Field-unit model rows, docs 41 and 50, hardware notes, verified findings,
  research index, MkDocs navigation, site home, and publication audit include
  the `TPN25.6E LA`/`TPN23.6E LA` service-manual facts and notes 72–73. The
  combined note 72 is split into one note per chassis manual.
- Docs 71–73 are expanded into standalone service-manual references:
  document maps, model coverage, specifications, safety/BOM rules, SAM /
  Factory / CSM service modes, error-buffer and panel option tables, software
  upgrade steps, troubleshooting, board/SSB/PSU maps, key ICs, circuit-sheet
  indexes, service-port/JTAG/eMMC pin details, bootstrap straps, and
  disassembly procedures. Doc 71 adds the full `SPN25.6E LA` 32-page manual
  index and factory/upgrade/NVM procedures.

### Notes

- Hardware work in this release ran on the lab `55PUS8000/12` only:
  read-only probes, the backup, the persistence reinstall, and a RAM-only
  carrier load with reads. No boot-area, `p9` or NFSB write was made.
- The service-manual facts are **VERIFIED (service manual)**. The eMMC
  pinout, debug pins, and full schematic or boardview stay **OPEN**. The
  slot-license reading in doc 48 is **INFERRED**.
- Test coverage is 152 tests.

## 0.4.30 - 2026-12-22

### Added

- [doc 68](docs/research/68-opencdm-thunder-shim-widevine-ce-cdm-2026-12-21.md)
  and `tools/opencdm-shim/`: `libocdm.so.0` exports the OpenCDM C API that WPE
  WebKit's Thunder EME backend expects and drives the stock Widevine CE CDM
  16.3/16.4. Provisioning, licence exchange, key statuses, and `Cdm::decrypt`
  to ordinary memory work in a WPE WebView on the author's `50PUS7810/12`.
  Audio, H.264/HEVC, `cbcs`, persistent sessions, and the secure video path
  remain open. The shim drives the stock CDM through its own API and does not
  bypass Widevine.
- [doc 69](docs/research/69-panfrost-option-research-2026-12-21.md): offline
  feasibility research for Mesa Panfrost on the TV's Mali-G52 r1. The render
  path exists, but the 6.1 kernel lacks Panfrost helper selects, a custom
  module bundle is needed, and one-GPU ownership conflicts with stock Weston,
  UI, and streaming apps. No TV changes made; status **INFERRED**.
- [doc 70](docs/research/70-wpe-webkit-m3-bringup-and-activity-state-bits-2026-12-21.md)
  and `tools/titan-shell/`: WPE WebKit 2.42.5 bring-up on `50PUS7810/12`.
  Documents first composited frames through Mali EGL and Mesa swrast, the
  `enum wpe_view_activity_state` `1 << 0` off-by-one that stalls the
  compositor, client-struct ABI traps, the mount-namespace gdb workaround, and
  early video checks.
- [WPE WebKit Buildroot guide](docs/guides/wpe-webkit-buildroot.md) and
  `tools/wpe-build/`: Buildroot 2023.02.11 recipe, defconfigs, host-toolchain
  workarounds, WebKit patches, GLIBC check, runtime packaging, and OpenCDM
  staging for the WPE WebKit 2.42.5 armhf runtime (GStreamer 1.22.9, EME,
  HTTPS/TLS).
- [Make your own launcher](docs/guides/custom-launcher.md),
  `tools/wpebackend-titan/`, and the WPE WebKit 2.52.6 recipe in
  `tools/wpe-build/wpe-2.52/`: `titan-render` hosts a web page as the TV's
  home screen, draws directly to stock Weston, receives remote keys through
  the app manager, starts the TV's apps, and exposes TV settings. Includes the
  page message API, install and rollback steps, and the engine's security
  limits (root, no WebKit sandbox, open only trusted sites).
- `tools/titan-shell/example-home/index.html` (minimal page) and
  `tools/titan-shell/launcher/` (proof-of-concept home page with app tiles,
  the Titan OS catalogue, and up to 58 TV settings; Outfit font under OFL,
  notice in `THIRD_PARTY_NOTICES.md`).
- README and docs now link [FreeTitan](https://github.com/abbguslof/freetitan)
  as the ready-made product layer from the same maintainer for a rooted Titan
  OS TV (local home, phone remote, Apple Home, setup). The two repos stay
  separate, and the toolkit keeps the research, root path, and launcher
  building blocks for any custom page or launcher.
- [doc 64](docs/research/64-libfwup-signature-verify-bypass-035-2026-12-14.md):
  `libfwup` signature-verify analysis on `V056.010.035.001` (PR #25). The
  RSA-2048/PSS/SHA-256 whole-image check runs before parsing, and the device
  holds only the public key. A weak `nvtfw_enable_secure_boot` symbol plus an
  MD5-only fallback would allow a root-only bypass; static analysis only, not
  demonstrated on hardware.
- [doc 65](docs/research/65-appmgr-shortcut-null-deref-stop-workaround-2026-12-18.md):
  `com.nvt.appmgr` v2.0.141 crashes at boot when an enabled SHORTCUT names a
  removed `shortcut_target` (PR #27). `[apps] nbrowser=n` triggers the
  `__INI_ParseGID` null-deref; keep `nbrowser=y` and set
  `state_of_initialize=STOP` to boot normally and reclaim ~290 MB.
- [doc 66](docs/research/66-appmgr-debug-cli-unlock-stdin-eof-2026-12-18.md):
  the appmgr debug CLI is gated by two commented INI lines and a Novatek
  init-order bug that leaves glibc's cached `_IO_EOF_SEEN` flag set on `stdin`
  (PR #28). Clearing bit `0x10` in `*stdin._flags` through `/proc/$PID/mem`
  unblocks the `dbg_input` thread; verified with `log4`, `net`, and
  `inidebug`.
- [doc 67](docs/research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md):
  stick-free CDP on the resident `nbrowser` of the 2023 `43PUS7608/12`
  (`TPN236E`, `236.006.169.001`) from the field report in issue #29. A
  `WRAPPER` shim adds `--remote-debugging-port=7788`;
  `--remote-debugging-address` stops this build's launcher, and `WRAPPER` must
  use the `exec /bin/sh <script>` form.
- `payloads/nbrowser_wrap.sh`: the verified `nbrowser` CDP shim for the 2023
  `TPN236E` launcher, with the `exec /bin/sh` export form and port 7788.

### Changed

- [Partition map](docs/reference/partition-map.md) explains the 55PUS8108/12
  EDID backup on TPN236E `236.006.169.001`: the firmware requests types 1, 2,
  and 7 at `0x2400`, `0x2500`, and `0x2600`, so the all-zero `0x2700` region
  is outside the selection. It also records the zero-byte
  `install_ambi_driver` marker checked by `install_fpga.sh`; live HDMI export,
  physical mapping, and Ambilight operation after restore remain **OPEN**.
- Notes 68–70 are numbered in the research index and MkDocs nav. The
  pre-implementation M4 design draft from the same PR set was dropped because
  note 68 documents the implemented shim; Panfrost is note 69 and the WPE
  bring-up note is 70. Cross-links, README, STATE, model rows, the site home,
  and the publication audit include the new notes.
- OpenCDM staging and docs now use the final `libocdm.so.0` naming throughout.
  `tools/wpe-build/stage-opencdm-shim.sh` installs `libocdm.so.0.1.0` and its
  symlinks; `package-runtime.sh` reports `libocdm.so.0.1.0`. The 2.42.5 guide
  marks the earlier `libThunder.so.0` build hashes as historical.
- Removed workstation paths from `tools/opencdm-shim/build.sh` and the
  reproduction notes in doc 57. The shim build requires `BR=/path/to/buildroot`.
- CI and the contributing test commands syntax-check the new WPE, OpenCDM, and
  launcher scripts. New `tests/test_wpe_build.py` covers shim staging and
  launcher catalogue generation.
- [doc 59](docs/research/59-swdl-override-persistence-ota-ver40-2026-12-13.md)
  §6 and §8 are corrected (PR #26): 035 is a full rebuild of the 032 tree
  under SDK `PPR5.027` → `028`, not "032 plus four files". A content diff
  shows 45 `ap` files differ (41 same-size recompiles), `apext`
  `browser.out` changed, and `fs` is byte-identical. The method note now
  requires content diffs rather than manifest-only diffs.
- `payloads/browser_wrap.sh` no longer claims `nbrowser` rejects all Chromium
  flags. On 2023 `TPN236E` it accepts `--remote-debugging-port` but not
  `--remote-debugging-address`; the `browser.out` shim stays `TPN256E`-only.
- [Chrome DevTools guide](docs/guides/chrome-devtools-without-devview.md) adds
  the 2023 `TPN236E` `nbrowser` path and points at doc 67.
- Model rows, STATE, the site home, the research index, the MkDocs nav, and the
  publication audit include notes 64–70. The nav is ordered 59–70.
- CI and the contributing test command syntax-check both wrapper payloads and
  the WPE, OpenCDM, and launcher scripts.

### Notes

- Notes 64–66 and 68–70 come from the author's own `50PUS7810/12` on
  `V056.010.035.001`; they are external reports and not maintainer-reproduced.
  Note 64 is static analysis only and its bypass remains untested. Note 69 is
  offline **INFERRED** research. The WPE runtime has only been tested on
  `TPN256E` units; do not install it on `TPN236E` without checking each piece.
- The WPE 2.52.6 engine runs as root without WebKit's sandbox and still has
  known unfixed WebKit advisories; read the recipe's security section before
  opening sites you do not trust.
- Note 67 and the `TPN236E` `nbrowser` path are external reports and not
  maintainer-reproduced.
- Test coverage is 130 tests.

## 0.4.29 - 2026-12-14

### Added

- [doc 60](docs/research/60-nam-generic-shortcut-local-launch-2026-12-14.md):
  NAM/NPC `generic` shortcut local URL launch (`libnam` registration + AppManager
  shortcut). REPORTED on `55PUS9050/12` (`058.010.032.001`, Prometheus); static
  matches on `056.002.236.191`; runtime verified on the replacement lab board
  2026-12-14 (pid 981, state `1`→`3`, local HTTP GET; repeat while state `3`
  failed).
- [doc 61](docs/research/61-novatek-native-video-hdr-rect-clip-2026-12-14.md):
  Novatek native video findings (HDR0 48-byte metadata, `rect-clip`, Opus/AAC
  and decoder ownership), static matches on the lab firmware, and lab runtime
  verification of VP9/HEVC/AV1/4K VP9/AV1/HEVC decode, HDR0 PQ/HLG events,
  rect-clip readback, Opus audio, and `/dev/video11` fallback; AAC sustained
  output, 4K60/4K120 cadence, HLG badge, Ambilight following (the `1926`
  Ambilight endpoints return `401` Digest without pairing), and media-lock
  ownership OPEN.
- [doc 62](docs/research/62-live-raw-emmc-at-rest-035-2026-12-14.md): live raw
  eMMC dump on `V056.010.035.001` (PR #24); confirms boot-stage payload
  encryption at rest, maps `aq`/`pq`/`frc_fw`/`ddrcfg`/`bootlogo`, and shows the
  `devcfg` keystore is wrapped at rest. Redacted manifest in
  `evidence/tpn256e-50pus7810-v010026/live-raw-partition-manifest.txt`.
- [doc 63](docs/research/63-key-handling-tee-vs-normalworld-ldpreload-035-2026-12-14.md):
  TEE-backed DRM keys versus normal-world device identity on 035 (PR #24); DRM
  keys stay in OP-TEE, the `PSTVK*` Matter/IoT identity key is recovered in
  normal world, and the separate `TitanOS-Signature` DM key was not located.
  Adds `tools/evp_hook.c` and the redacted key-trace summary.
- `tools/evp_hook.c`: fail-safe `LD_PRELOAD` interposer for tracing EVP and
  `TEEC_InvokeCommand` on the author's own unit; not a key-exfiltration path.
- `tools/nam_shortcut.c` and `tests/test_nam_shortcut.py`: clean-room MIT probe
  for probing or launching the `generic` shortcut using the observed ABI.
- Notes 60–61, the new probe, and the model/state/research indexes link the
  Prometheus-originated findings; doc 59 records the independent storage and
  maintenance observations.
- [replacement board root evidence](evidence/deep/2026-12-14-replacement-root.md):
  the replacement mainboard's USB root, read-only backup, and persistent root
  verified after a USB-less cold boot. Boot chain stock.
- [replacement board baseline evidence](evidence/deep/2026-12-14-replacement-baseline.md):
  read-only inventory, Dropbear SSH, kernel carrier, backlight, runtime NFSB
  raw mount, NAM `generic` shortcut launch, and browser VP9 playback on the
  replacement board.
- [native video runtime evidence](evidence/deep/2026-12-14-native-video-runtime.md):
  VP9, HEVC, AV1, and 4K VP9/AV1/HEVC OMX decode, `HDR0` PQ/HLG metadata
  forwarded as SDP colour events, `rect-clip` geometry readback, Opus hardware
  audio, AAC output-gap observation, and concurrent `/dev/video10` →
  `/dev/video11` fallback on the replacement board.
- `tools/gst_harness.c` and `tests/test_gst_harness.py`: dlsym-based armhf
  GStreamer harness for the stock plugins; compile check on the host. Naming
  the decoder `name=dec` prints `decoded-frames` and `dropped-frames`.
- `tests/test_evp_hook.py`: host compile and trace-surface checks for
  `tools/evp_hook.c`.

### Changed

- STATE, docs 25/48/60/61, docs 23, the deep-jailbreak roadmap, the recovery
  gate, the evidence indexes, and the replacement evidence record the 2026-12-14
  setup, root, backup, persistent hook, baseline checks, and runtime findings
  on the replacement mainboard. The original board remains in the XBoot loop;
  the original board's p9 image and backup must not go on the replacement board.
- `payloads/persist_root.sh` replaces the runtime BusyBox through a temporary
  file and `mv -f`; a manual re-run while the listener is active no longer hits
  `Text file busy`. The host test covers the atomic replace and the updated
  guide notes it.
- `tools/nam_shortcut.c` now prints its own usage name; the host test checks the
  usage text. The board photos moved out of the public tree to the local
  workspace because they contain serials and QR codes.
- Notes 61 and the native video indexes now link the extended runtime evidence
  and the `gst_harness` tool; the native video limits list the remaining AAC,
  cadence, HLG badge, Ambilight, and media-lock checks.
- PR #24 is merged with notes 62–63 renumbered from 60–61 to avoid colliding
  with the NAM/native-video notes; the model rows, state, site home, research
  indexes, nav, evidence README, and publication audit include them.
- Strict-doc links in notes 48/60/61/62/63 now point at repository URLs instead
  of paths outside `docs/`; `tools/evp_hook.c` compiles cleanly with `gcc` and
  armhf Zig using `-Wall -Wextra -Werror`.
- Native video runtime extended with 4K60/4K120 HEVC decode (30/30, dropped
  0), AAC raw/ADTS/framed variants, browser-plus-native concurrency, and the
  HLG badge/OSD framebuffer limitation; note 61 and the runtime evidence are
  updated.

### Notes

- Prometheus is GPL-3.0-or-later; the toolkit probe is an independent MIT
  implementation. The external hardware findings are REPORTED and not
  maintainer-reproduced. The replacement lab board ran the NAM shortcut,
  browser VP9 playback, VP9/HEVC/AV1/4K VP9/AV1/HEVC decode (including
  4K60/4K120 HEVC), HDR0 PQ/HLG events, rect-clip readback, and Opus audio;
  AAC sustained output, physical 4K60/4K120 cadence, HLG badge, Ambilight
  following, and foreground/media-lock policy remain OPEN.
- Test coverage is 127 tests.

## 0.4.28 - 2026-12-14

### Added

- [doc 41](docs/research/41-tpn236e-55pus8108-2026-11-21.md): One Button
  Recovery prerequisites for the 55PUS8108/12.
- [partition map](docs/reference/partition-map.md): the 55PUS8108/12 NVM
  partition and EDID blocks.
- `50PUS7810/12` (`TPN256E`, `TPN256E_V056.010.026.001`) as a REPORTED field
  unit: USB autoroot and `customer_env.sh` persistence work; the
  `/swdl/telnet/telnetd` hook is absent on this build; `boot0 == boot1`.
- [doc 50](docs/research/50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md),
  `payloads/browser_wrap.sh` and the
  [Chrome DevTools guide](docs/guides/chrome-devtools-without-devview.md):
  CDP on the launcher without the DevView PIN.
- [Docs 51–59](docs/research/index.md): DevView/qa-loader/NetTV gate,
  permissive v33, UART RX software path, Dropbear, Cactarium, USB networking
  gap, firmware integrity, custom-firmware feasibility, and `/swdl` OTA
  persistence with `TIMGPKGVER40`.
- Evidence set `evidence/tpn256e-50pus7810-v010026/`.

### Changed

- The README, supported-models page, site home, FAQ, STATE, research index and
  nav include the 50PUS7810/12 unit and notes 50–59.
- The CDP guide records rollback and the LAN threat model; `SECURITY.md` now
  names the `:9222` developer surface.
- The changelog is cut to 0.4.28; `pyproject.toml` is 0.4.28.
- Test coverage is 118 tests.

### Notes

- The 55PUS8108/12 PRs and the 50PUS7810/12 work are external and not
  maintainer-reproduced.
- Only the vendor public key is included in the firmware-integrity evidence; no
  private key or firmware AES key is reproduced.
- The UART RX hardware path remains a handoff, and the custom-firmware
  conclusion is limited to userspace persistence; a self-signed boot image is
  blocked by the encrypted boot chain.

## 0.4.27 - 2026-12-06

### Added

- [doc 41](docs/research/41-tpn236e-55pus8108-2026-11-21.md): passive SERV.U
  boot output on the `55PUS8108/12`. One receive-only recording of a restart
  contained XBoot and early Linux output. The evidence table records the byte
  span and the owner's menu check. Connector levels, the full pinout and
  interactive console operation remain OPEN.
- `55PUS9050/12` (`TPN258E`, `TPN258E_V058.010.032.001`) as a REPORTED field
  unit: USB autoroot, `uid=0`, key-only Dropbear SSH, JointSpace v6 pairing and
  remote, and a RAM-only SSH session after USB removal. Direct app launch is
  TESTED-NEGATIVE; the Apps key opens AppManager's `generic` app with a local
  backend. Hardware VP9 video decode runs through Opera's OMX/MFC path; Opus
  hardware decode is not established. The device tree names the SoC
  `NT72676`. Cold-boot persistence, deep standby, downgrade and full eMMC
  recovery remain OPEN.

### Changed

- The 55PUS8108/12 target scope, site home, research index, evidence index and
  SERV.U note link the passive capture.
- The 55PUS9050/12 row is in the README, the supported-models page, the site
  home, the FAQ and STATE.
- The changelog is cut to 0.4.27; `pyproject.toml` is 0.4.27.
- Test coverage is 118 tests.

### Notes

- The 55PUS8108/12 capture and the 55PUS9050/12 report are external and not
  maintainer-reproduced.
- The 55PUS9050/12 SoC is device-tree-reported and its video decode path is
  reported, not independently verified. Hardware Opus decode is not
  established.

## 0.4.26 - 2026-11-28

### Added

- [doc 49](docs/research/49-nt72690e-2026-selinux-exec-transition-2026-11-24.md):
  first field report for `55PQS8501/12` (`TPN266E`, `NT72690E` 2026 platform
  generation). USB autoroot and the `/swdl/telnet/telnetd` persistence variant
  worked unmodified. This generation's `idtv` loads the cloud launcher
  (`app.titanos.tv`), not a local `mframework/webui/PHI/page`; the embedded
  Chromium's DNS-over-HTTPS defeats a `/tmp/resolv.conf` redirect; and
  `chcon`-ing an ELF to a target domain's exec type and `execve()`-ing it
  crosses a `runcon`-denied SELinux transition, two hops
  `initrc_t` -> `appmgr_t` -> `tpvopera_t`, reaching a working CDP target.
  Display takeover is TESTED-NEGATIVE.
- [doc 41](docs/research/41-tpn236e-55pus8108-2026-11-21.md): `55PUS8108/12`
  follow-up with measured eMMC user and boot areas, a fixed UID 0 command in
  two boots, a native ARM probe, a stored board-family template, and ARM VM
  loader results.
- Model row for `55PQS8501/12` as **REPORTED** in the README, the
  supported-models page, and the site home.

### Changed

- `55PUS8108/12` stays **REPORTED**: the fixed UID 0 command ran in two boots
  and the ARM probe ran, while unattended persistence and restore remain
  **OPEN**. The evidence set covers 16-25 November and the research index
  records the board template and loader results.
- The FAQ and the verified-findings page link the 2026 generation; the display
  takeover is recorded as a dead end.
- The changelog is cut to 0.4.26; `pyproject.toml` is 0.4.26.
- Test coverage is 118 tests.

### Notes

- The 55PQS8501/12 work is external and not maintainer-reproduced. The IPC and
  DirectFB layer-selection questions remain open.

## 0.4.25 - 2026-11-22

### Fixed

- `tools/autoroot_usb.py` creates the unlabelled FAT32 partition the TV needs
  with dosfstools 4.2. It no longer passes `-n ""` to `mkfs.fat` or runs
  `fatlabel DEVICE ''`, which fails with `labels can't be empty or white space
  only`. The tool reads the label from the filesystem and clears a stale label
  with `fatlabel --reset` (issue #12).

### Changed

- The label check uses `fatlabel` instead of `lsblk`'s cached udev/blkid value,
  so a WSL2 host no longer reports a label from the previous filesystem.
- The USB autoroot docs list `fatlabel` and show the reset command; the testing
  guide records the label tests.
- The changelog is cut to 0.4.25; `pyproject.toml` is 0.4.25.
- Test coverage is 118 tests.

### Notes

- A fresh FAT32 filesystem is already unlabelled; the reset is a safety net.
  Repair an existing stick with `sudo fatlabel --reset /dev/sdX1`.

## 0.4.24 - 2026-11-22

### Added

- Research note 48, the A/B switch failure: slot 0 fails the XBoot `lnikauth`;
  the old slot 1/boot1 is the licensed pair; the recovery is p9 DBFG 2 and
  `EXT_CSD 0x50`.
- Redacted evidence for the 2026-11-22 A/B failure and recovery values.
- The eMMC boot-selection recovery section in the recovery gate guide.

### Changed

- The A/B switch status moves from planned to TESTED-NEGATIVE across STATE, the
  roadmap, notes 31/46, the README, the site home, and the indexes. The notes
  record that the vendor update wrote slot 0 but the live boot stayed slot 1;
  slot 0 is not licensed.
- The app-layer update row no longer claims slot 0 activated; the live boot was
  slot 1.
- The changelog is cut to 0.4.24; `pyproject.toml` is 0.4.24.
- Test coverage is 115 tests.

### Notes

- The TV stays in the XBoot loop; the recovery write is not done.
- The eMMC write needs a programmer or a shop. A soldering iron alone cannot.
- The board photos, p9 image, and full backup stay local; no serials or images
  are committed.
- No modified boot-area write.

## 0.4.23 - 2026-11-22

### Added

- Research note 47, Titan OS control field reports for `55PML9019/12`
  (`TPN248E`, `248.010.000.121`) and `77OLED759/12`: JointSpace 6.1, Titan
  MQTT, DIAL, Wake-on-LAN, the Ambilight Off settings node, source macros, and
  JointSpace stability limits. The note cites the two public MIT projects and
  reproduces no code, keys, certificates, or blocklists.
- Model rows for the two reported control-only units.

### Changed

- The model tables and index link the new report. The changelog is cut to
  0.4.23; `pyproject.toml` is 0.4.23.

### Notes

- External reports only. Neither unit was tested for root, persistence,
  boot-chain access, or recovery. No root conclusion is drawn.

## 0.4.22 - 2026-11-22

### Added

- Research note 46, the Level 4 boot-chain map: the live A/B hashes, the static
  NVHC/VTBL/U-Boot slots, the encrypted XBoot pair, the 260-byte component
  trailers, the app-layer secure-boot stub, and the eMMC boot-part switch
  (`nvt_emmc_set_boot_part_id`, CMD6 index `0xb3`).
- Redacted evidence for the 2026-11-22 read-only boot-chain map.

### Changed

- STATE, the roadmap, the research index, the FAQ, the site home, the README,
  and the evidence index point at the Level 4 map. The A/B recovery switch and
  the corrupted-image restore are the next tests.
- The changelog is cut to 0.4.22; `pyproject.toml` is 0.4.22.

### Notes

- Read-only. No boot-area, eMMC, or FDT writes.
- The A/B switch and corrupted-image restore need explicit go-ahead.
- The XBoot/component keys and the `lnikauth` check remain open.

## 0.4.21 - 2026-11-22

### Added

- Research note 45, the custom NFSB mount: a host-built SquashFS + NFSB
  header/tree mounts read-only through `nvt_dm_setup_linear` +
  `nvt_dm_setup_nfsb` on a loop copy, and the marker file reads back.
- `tools/nfsb_verity.py` handles the single-data-block case: dm-verity has zero
  hash levels, so the root is `H(salt || data)` and there is no tree block; the
  root matches `veritysetup`.
- Redacted evidence for the 2026-11-22 custom-mount run.

### Changed

- The "custom mountable NFSB" item moves from OPEN to VERIFIED across STATE, the
  roadmap, the research index, the FAQ, the site home, the README, note 44, and
  the evidence index. The Level 4 recovery/boot-chain gate is next.
- The changelog is cut to 0.4.21; `pyproject.toml` is 0.4.21.
- Test coverage is now 115 tests.

### Notes

- The run uses a read-only loop copy; the live rootfs and `/dev/nfsb-*` are not
  touched, and reboot restores the live state.
- The minted header keeps the stock RSA signature, which is invalid for the
  changed fields; the direct setup call skips the header check. A bootable
  modified NFSB remains blocked.

## 0.4.20 - 2026-11-22

### Added

- Research note 44, the dm-verity data path: the stock `fs1` verifies the hash
  tree algorithm and on-disk layout, and a modified data block reads through the
  verity device after the tree is recomputed and the header root digest at
  `0x6f` is replaced. The stock tree/digest control returns EIO.
- `tools/nfsb_verity.py` (`verify`/`rebuild`) and
  `tests/test_nfsb_verity.py`. The rebuild reproduces the live-tested modified
  image byte-for-byte.
- Redacted evidence for the 2026-11-22 data-path run.

### Changed

- The dm-verity data path moves from OPEN to VERIFIED across STATE, the roadmap,
  the research index, the FAQ, the site home, notes 37/38/43, the README, and
  the evidence index. A custom mountable NFSB image is the new next target.
- The changelog is cut to 0.4.20; `pyproject.toml` is 0.4.20.
- Test coverage is now 114 tests.

### Notes

- The run uses read-only loop copies; the live rootfs and `/dev/nfsb-*` are not
  touched, and reboot restores the live state.
- The proof is a raw block read through the verity device, not a mounted
  modified SquashFS. A bootable modified NFSB remains blocked.

## 0.4.19 - 2026-11-22

### Added

- Research note 43, the full NFSB dm mapping: the reversed
  `nvt_dm_setup_linear`/`nvt_dm_setup_nfsb` ABI, the big-endian header field
  map, the `linear` and `verity` target strings, and a hardware run where a
  read-only loop copy mounts the stock SquashFS through the verity device.
- Redacted evidence for the 2026-11-22 dm mapping run.

### Changed

- The NFSB dm mapping moves from OPEN to VERIFIED across STATE, the roadmap,
  the research index, the FAQ, the site home, notes 37/38/40, and the evidence
  index. The dm-verity data path is the new next gate.
- The changelog is cut to 0.4.19; `pyproject.toml` is 0.4.19.

### Notes

- The test is lab-only and uses a loop copy; the live rootfs and `/dev/nfsb-*`
  are not touched. Reboot restores the live state.
- A modified data block still fails dm-verity; no boot-chain or boot-area write
  is claimed.

## 0.4.18 - 2026-11-21

### Added

- Research note 41, the `55PUS8108/12` (TPN236E) field report on
  `236.006.169.001`: one privileged boot record, browser playback, USB
  diagnostics, the debug-menu help-branch finding, the OpenMAX guest result,
  and the source archive inventory.
- Research note 42, the live-verified `43PUS7608/12` root chain: the USB
  `nbrowser_log_to_file` flag opens CDP, the launcher RPC bridge injects a
  shell command as `idtv`, and `customer_env.sh` grants root on reboot. The
  note also records the second static `Usbsoftwarestart.ui` sink and the adID
  telemetry leak.
- `50PUS8909/12` (`TPN248E`, `TPN248E_V248.010.000.121`) field-report entry in
  the model tables, including the failed USB autoroot and the offline `ttyS0`
  getty and empty root-password findings. The installed 2026 build is untested.
- Redacted browser and USB evidence set for `55PUS8108/12`.

### Changed

- `43PUS7608/12` moves from **REPORTED / OPEN** to **REPORTED (root)** across
  README, the model page, docs index, the truth table, SECURITY, the roadmap,
  and notes 34-36. The default boot still has no CDP and no network entry; the
  new path is physical.
- The 55PUS8108/12 chassis is `TPN236E`, the note filename carries the date,
  the note uses the standard Status/Target header, and the evidence index uses
  a table row.
- `55PUS8108/12` is indexed in README, the model page, and the docs index.
- `43PUS7608/12` stick-free persistence is recorded: the FAT32 stick was
  removed before boot, `/media/` stayed empty, the boot script wrote
  `root_proof.txt` at about 12 s, root returned as `initrc_t`, and both
  listeners and ACCEPT rules were present.
- The test badge reports the current 105 tests.

### Notes

- The maintainer did not reproduce the field units. The 43PUS7608/12 root
  chain and the 55PUS8108/12 privileged boot record remain external reports.
- The 43PUS7608/12 stick-free validation is one external reboot. Repeated
  stick-free boots and a recovery test are not claimed.
- The 43PUS7608/12 note omits a ready-to-run payload and keeps the execution
  primitive and anchors.

## 0.4.17 - 2026-11-20

### Added

- Level 3.5 reusable kernel carrier: `tools/build_carrier.py` merges a
  KCFI-aware sysfs mailbox into the user's `ndp_logo.ko`, and
  `tools/carrier_ctl.py` resolves symbols and drives 64-bit read/write/call,
  `dump`, `poke`, `scratch`, and `selftest`. The carrier loads, exposes the
  `carrier` parameter, and rolls back cleanly.
- Runtime `nfsb_verify` patch: the carrier patches the verifier with
  `aarch64_insn_patch_text_nosync`. The pristine header returns 0, a modified
  signature returns `0xffffbf00`, and the patched function returns 0. The
  runtime mount-path check `nvt_dm_check_nfsb` rejects a modified loop copy
  unpatched and accepts it after the patch (`NFSB header found and verified`).
- `ndp_led` PWM backlight: the exported `KER_LED_PWM_HWFR_Get_Duty`/`Set_Duty`
  path reads channel 0 duty `20000`/offset `105`, dims to `10000`, and restores.
  The change is non-persistent; a reboot returns the default.
- Read-only `dm_table` probe (`tools/probe/dm_table.c`) for device-mapper
  tables and device lists.
- Redacted hardware evidence for the carrier, verifier patch, backlight, and
  NFSB mount check.

### Changed

- `carrier_ctl.py` adds `dump`, `poke`, `scratch`, and `selftest`, and
  normalizes `/proc/kallsyms` addresses.
- The Level 3.5 docs and roadmap record the verified carrier, verifier patch,
  mount-path check, and backlight, and the open full NFSB dm mapping.
- Test coverage is 105 tests; the suite, compile step, and shell syntax checks
  pass.

### Fixed

- `carrier_ctl.py sym` rejected `/proc/kallsyms` addresses that lacked a `0x`
  prefix; the resolver now emits `0x` and the guard accepts it.

### Notes

- The carrier and verifier patch are lab-only, non-persistent, and require the
  user's own vendor `ndp_logo.ko`.
- The `nfsb` mount helper is init-only; `nvt_dm_setup_nfsb` creates a `verity`
  target. The full dm mapping test remains open.

## 0.4.16 - 2026-11-16

### Added

- Issue #8 static follow-up for `TPN236E_236.006.169.001`: serial-console root
  login candidate, browser CDP runtime flags and the physical USB
  `nbrowser_log_to_file` path, active `cmd_daemon`/`msg_server` root queues,
  the factory-console finding, the `idtv` SELinux group map, the refuted
  `core_helper` path, and the `apexe_ext` service layer.
- The new findings are physical/local only. No remote entry was found.

### Changed

- Corrected doc 35: `msg_server` and `cmd_daemon` both have `idtv_exec_t`;
  `msg_server` runs as `initrc_t`; `cmd_daemon` is active via `nvt.app.ini`.
- Clarified that CDP `:7788` is closed on default boot, and that a physical USB
  flag can enable it on the next browser launch. This is not a remote path.
- Consolidated the roadmap unit model: `55PUS8000/12` is the lab; the named
  models and other models are read-only field units.
- Test coverage is 72 tests.

## 0.4.15 - 2026-11-15

### Added

- Searchable MkDocs Material documentation site on GitHub Pages:
  `https://abbguslof.github.io/philips-titanos-tools/`.
- The site adds clean URLs, full-text search, model pages, task paths, and a
  sitemap while keeping the deep research notes in Markdown.
- GitHub Discussions with a welcome thread and a community page. The issue
  chooser and CONTRIBUTING now link to Discussions.
- The site and community links are in README, the docs index, and the project
  page.

### Changed

- Documentation now builds from `docs/` with `mkdocs build --strict` in CI.
  The generated `site/` directory is not committed.
- The documentation index moved to `docs/research/index.md`; the root README
  and the site link to it.
- Aligned `SECURITY.md` with GitHub private vulnerability reporting: direct
  report link, CWE guidance, and the 10-per-day fallback. The issue chooser,
  CONTRIBUTING, and community page link to the private form.
- Updated the `70PUS8108/60` field note with the volume-body confirmation,
  hard-blocked `1926` routes, launch-independent `:7788`, and the `58012`/SSDP
  results. Issue #5 remains closed; conclusions are unchanged.
- Test coverage is 72 tests.

## 0.4.14 - 2026-11-15

### Added

- Recorded the externally verified `TPN236E_236.006.169.001` artifact
  identity in `docs/research/35`: ZIP and `Autorun.upg` SHA-256, the
  621,094,116-byte `Autorun.upg`, 19/19 stored/actual MD5s, and the verified
  PIMG offsets.
- `169.001` static follow-up: `stbc_emmc` 8051 firmware, the `xboot` 8051
  loader and second boot-ROM/OTP layer, no `eburner`/`sys_run`/`kerupm`, and
  the `libfwup.so` FW40 key locations.
- Live follow-up: no CDP endpoint on any of the eight open ports; the
  `CDP -> idtv` candidate is closed. `msg_server` is a local root `system()`
  queue that needs `idtv` execution and is not an initial entry.
- README, research index, and `STATE` link the `169.001` follow-up.

### Changed

- `docs/research/03` marks the offset table externally verified on
  `169.001`; the `135.001` reference list remains version-specific and its
  exact artifact hash is still open.
- `docs/research/34` records the external `169.001` verification and the
  closed CDP candidate.
- Refreshed the deep-jailbreak roadmap and external-report summary.
- Improved discoverability with a model-support table, FAQ, release-notes
  link, and expanded search keywords.
- Test coverage is 72 tests.

## 0.4.13 - 2026-11-15

### Added

- `43PUS7608/12` (`TPN236E`) field scan and static notes in
  `docs/research/34`: eight open ports, the expired MQTT certificate,
  `:7788` closed, no network entry vector, and the contributor-local
  `236.006.135.001` static findings.
- The README model-support row and the research index link the new note.
- A derived VER40 offset table in `docs/research/03`; the package size
  `621,094,116` closes at `0x250524e4`. Rows 16-18 correct the earlier
  derivation; SHA-256 and stored-MD5 values remain open.

### Changed

- Removed the unrelated custom-userspace project from public docs and raw
  evidence. The private userspace is out of scope; raw captures omit it.
- `docs/research/03` now states that partition targets are firmware-specific:
  `TPN236E` uses `p16`, while `TPN256E` `fs0`/`fs1` use `p19`/`p20`. The
  no-`quick_debug` and OverlayFS findings are marked `TPN236E`-specific.
- `docs/research/33` links the second field report and records the port
  differences (`8883`/`9080` open, `49152`, `:7788` closed).
- Recorded `:7788` as closed on the `43PUS7608/12` field unit and updated the
  issue #3 line references.
- Test coverage is 72 tests.

## 0.4.12 - 2026-11-14

### Added

- Genuine vendor VER40 USB update verified on the 8000: the app-layer accepted
  `PH_2K25_ALL_EU_NT72690_TPN256E_V056.002.236.191_upgrade.pkg` as
  `autorun.upg`, loaded it, validated it, and programmed active slot 0
  (`p15`/`p17`/`p19`). AC-on activated it; firmware `002.236.191`.
- The eMMC boot area changed: boot0 `1c74949e…` new; boot1 `eee415…` recovery.
  The old main slot 1 (`p16`/`p18`/`p20`) is the recovery pair.
- Root and persistence survived the update: `uid=0`, dropbear `:2222`,
  telnetd `:2323`, `customer_env.sh`, and the persistent root.
- `p9` post-update `7e8fca3d…`; `p1`/`p2`, `p13`/`p14`, `p21` unchanged.

### Changed

- The app-layer RSA verifier is the barrier for a modified package. The next
  route is the patched `libfwup` and a modified VER40 component.
- Test coverage is 72 tests.

## 0.4.11 - 2026-11-14

### Added

- Classic eburner initramfs map: the `eburner` uImage carries a gzip cpio at
  component offset `0xfd8948` with `/etc/init.d/S21eburner.sh`,
  `nvt_extract_sys_run`, and `nvt_eburner`. The script reads a USB image at
  `/media/sda1/nvt_tv_firmware.img` (or `nvt_eburner_img=`), extracts
  `sys_run`, and runs `/tmp/sys_run/run.sh`; it does not read
  `/swdl/autorun.upg`.
- p9 metadata layout: `PPCH` pptbl0/1 at `0x400`/`0xa00`, `FWVR` vinfo at
  `0x1000`, `UPST` at `0x3600`, `BTFG` bflag (inferred) at `0x3800`, and
  `PKG_ready` at `0x3e00`; mapped the `libfwup` bflag/pptbl functions.
- Confirmed `DEV_UART_Set_SWEburnerOnOff` (`/dev/ntkstbc`, ioctl
  `0xc0105310`, 16-byte struct) and the app reset wrappers.
- Tested the full classic package on the USB plus the p9 metadata; the eburner
  produced no `update-proof.txt`, `PKG_SUCCESS`, or p9 markers.

### Changed

- The app-layer `/swdl` path and the classic USB eburner path are separate.
- The eburner entry trigger/boot flag remains open.
- Test coverage is 72 tests.

## 0.4.10 - 2026-11-14

### Added

- `70PUS8108/60` (`TPN236E`) correction: the `POST` `503` was a
  `curl --digest` bodyless-probe artifact, not a TV-side refusal. A body-bearing
  `POST /6/input/key` returned `200` and changed the volume. The same unit
  accepted `1926` control requests without enforcing pairing. This correction
  withdraws the first pairing claim.
- Independent external confirmation of the `TPN236E_236.006.135.001` VER40
  package: `parse_timg.py --verify` reported 19/19 component MD5s OK on a fresh
  public download. Added the reference component list to `docs/research/03`.
- GitHub issue forms for field reports and for tooling, docs, or accessibility
  problems.
- `ACCESSIBILITY.md` with the docs and Ambilight studio scope, known gaps, and
  reporting path.

### Changed

- `tools/jointspace_client.py` accepts a non-JSON 2xx body instead of raising
  on the HTML `Ok` response. Added a regression test.
- `SECURITY.md`, `docs/research/08`, `12`, `33`, `evidence/README.md`, and the
  indexes record the unauthenticated `1926` control surface and the corrected
  `POST` result.
- Test coverage is 72 tests.

## 0.4.9 - 2026-11-14

### Added

- External `70PUS8108/60` (`TPN236E`) field report: read-only network surface,
  JointSpace 6.1 behavior, the POST `503` anomaly, and no network entry vector.
  Status: REPORTED. No raw capture was supplied.
- `docs/research/33-tpn236e-70pus8108-network-surface-2026-11-14.md` and the
  index rows.

### Changed

- Test coverage is 71 tests.

## 0.4.8 - 2026-11-14

### Added

- NDAL V4L2 reset helper test: `NDAL_VideoExt_OpenDevice(0, 0xA)` selects
  `/dev/video24`, then `PLAT_SYS_ResetByHWWDT_PowerOnEventACOn` resets the TV.
  One full-wrapper run left `/swdl/autorun.upg` removed; p9 stayed
  `PKG_ready`, `misc + 0x4000` was zero, `/swdl/eburner-proof.txt` was absent,
  and the boot areas were unchanged.
- The raw V4L2 `G_EXT_CTRLS` reset the TV and left the package. The 0.4.11
  entry records the USB/eburner correction.

### Changed

- Corrected the NDAL V4L2 control: id `0x0f170f1f` (AC-on) and `0x0f170f29`
  (plain), class `0x0f170000`, ioctl `0xc0185647`, 20-byte controls with value
  pointers, target `/dev/video24`, provider `libv4l2.so.0`, and the ioctl fd at
  `0x50d90`.
- The eburner entry is open; the 0.4.11 entry maps the classic USB initramfs.
- Test coverage is 71 tests.

## 0.4.7 - 2026-11-14

### Added

- `docs/research/32-ndal-v4l2-reset-2026-11-14.md` and
  `evidence/deep/2026-11-14-ndal-v4l2-reset.md`: the NDAL V4L2 STBC reset
  functions, the initial control reading (`0xf17f1f`, class `0x0f170000`,
  ioctl `0xc0185647`; corrected in 0.4.8), and the next helper.
- Paused-`appmgr` retry: the p9 package stayed staged across the AC cycle, but
  the eburner did not enter (`PKG_ready`, `0x4000` zero, no proof). The STBC/AC
  entry was not repeatable.
- Cleanup: vendor `/swdl/autorun.upg` `74d2790a…`, p9 `c32f354f…`, STBC off,
  boot areas `eee415…`.

### Changed

- Test coverage is 71 tests.

## 0.4.6 - 2026-11-14

### Added

- `ntkctl --data HEX` for an exact hex ioctl buffer.
- Direct `/swdl` staging test results: the eburner was entered via the STBC
  eburner mode and AC-on, consumed the classic package, but the `run.sh` proof
  and `PKG_SUCCESS` did not appear. The app layer restored the vendor package.
- The vendor AC-on reset (`PLAT_SYS_ResetByHWWDT_PowerOnEventACOn` /
  `NDAL`) path and the `gdbserver`/`idtv` failure.

### Changed

- Test coverage is 71 tests.

## 0.4.5 - 2026-11-14

### Added

- Eburner flag mapping: `PKG_ready<path>` at `misc + 0x3e00`, STBC ioctl
  `0xc0105310`, and a no-op eburner status function.
- Direct `/swdl` staging plan in the app-layer update gate note and evidence.

### Changed

- Test coverage is 71 tests.

## 0.4.4 - 2026-11-14

### Added

- App-layer update gate analysis: USB trigger, `/swdl/autorun.upg` is
  `TIMGPKGVER40`, RSA public-key verifier, no private key, and the direct
  `/swdl` staging bypass plan.
- `docs/research/31-app-update-gate-2026-11-14.md` and
  `evidence/deep/2026-11-14-app-update-gate.md`.
- Correction in `docs/research/30`: the app-layer USB update expects
  `TIMGPKGVER40`; the local classic package is not valid for that path.

### Changed

- Test coverage is 71 tests.

## 0.4.3 - 2026-11-14

### Added

- Same-byte restore test on `mmcblk0boot0` and `mmcblk0boot1`: the stock bytes
  were written back, read-back hashes verified, `force_ro` restored, and both
  cold boots returned root. No modified image was written.
- Evidence and recovery docs now record the restore result.

### Changed

- The recovery gate now separates the verified same-byte restore from the still
  open corrupted-image recovery path.
- Test coverage is 71 tests.

## 0.4.2 - 2026-11-14

### Added

- `STATE.md`: current verified state, live drift, and the next gate.
- `docs/guides/recovery-gate.md`: backup and restore runbook for boot-chain
  work.
- `evidence/deep/2026-11-14-emmc-backup.md`: sizes and hashes for the
  recovery-gate backup. Raw images stay off the repo.
- `docs/research/30-update-path-2026-11-14.md` and
  `evidence/deep/2026-11-14-update-path.md`: component map, MD5-only burner
  checks, live slot matches, and the prepared dump-only test package.

## 0.4.1 - 2026-11-14

### Added

- `TIMGPKGVER40` container support (newer 2023+ Titan OS packages) in
  `tools/firmware/parse_timg.py`, including a walk-validated component scan and
  per-component MD5 verification. The format reference and extraction guide
  document both revisions.
- External `77OLED760/12` (TPN258E) report: USB autoroot, `/swdl` persistence,
  and SSH after USB-less cold boots (`evidence/tpn258e-77oled760/`).

### Fixed

- `parse_timg.py --verify --extract` on a VER40 package now extracts after a
  successful per-component check instead of returning early.

### Changed

- Test coverage is 71 tests.

## 0.4.0 - 2026-11-12

### Added

- Redacted external autoroot evidence for the `55PUS8450/12` variant
  (`evidence/tpn256e-variant/`). The logs confirm the USB root path and the
  `mmcblk0p19` root partition; the `/swdl` persistence result remains REPORTED
  until a USB-less `root_boot.log` is available.
- `tools/deep_probe.py`: redacted read-only live inventory for the 8000 lab and
  field units.
- `tools/bootchain_dump.py`: read-only local pull of the 8000 boot areas and
  metadata partitions.
- `tools/bootchain_inspect.py`: local uImage header/data CRC, entropy, embedded
  image, and marker inspection.
- `tools/boot_metadata.py`: local `PPCH`/`STBC`/`VTBL` parsing and `p9` boot
  metadata scanning.
- `payloads/emmc_backup.sh`: read-only full eMMC user-area and boot-area
  backup to a mounted USB filesystem.
- Deep-jailbreak roadmap, recovery-engineering plan, 8450 portability plan,
  boot-image map, and update-package map (`docs/research/25`-`29`).
- Deep boot-chain evidence summary (`evidence/deep/`).

### Changed

- Front-facing docs now present the toolkit for Philips TVs running Titan OS on
  the Novatek NT72690 platform. The `55PUS8000/12` is named as the maintainer's
  tested model, other models are marked untested, and reports or PRs for other
  models are invited.
- Test coverage is 67 tests.

## 0.3.0 - 2026-11-11

### Added

- Repo banner at `assets/banner.svg` for the front README.
- Firmware-variant persistence via the vendor `/swdl/telnet/telnetd` seam
  (`docs/research/24`), reported and hardware-tested by **Pedram** on
  `55PUS8450/12`, firmware `TPN256E_V056.010.032.001`. The report is labelled
  `REPORTED`; it is not independently reproduced by this repo.
- Research note 24 records the negative result (`customer_env.sh` absent from
  `run.sh`), the working `/swdl` wrapper, the USB-less cold-boot check, and the
  other `/swdl` service seams as open follow-ups.
- `payloads/persist_root.sh` now detects whether `run.sh` sources
  `customer_env.sh` or whether `run_custom_impl.sh` has the
  `/swdl/telnet/telnetd` check, and installs the matching hook. It aborts
  without writing if neither is present.
- `REPORTED` status label for external hardware reports.

### Changed

- Rebuilt the front README around a quick-start path, firmware-hook diagram,
  verification tables, tool index, and proof section.
- Persistent-root and restore-to-stock guides now diagnose the live hook before
  installing and cover both variants.
- Glossary, payload, partition, research cross-reference, and index docs cover
  `/swdl` and both hooks.
- Test coverage is 43 tests.
- Version 0.3.0.

## 0.2.0 - 2026-11-10

### Added

- Live inventory (`docs/research/18`): boot, SELinux, mounts, device nodes,
  OP-TEE, dm-verity, and the live overlay drift.
- Control-surface map (`docs/research/19`): the measured `ntkmem` ABI
  (`0x35`, `0x4d01`, `0x4d02`), V4L2 HDMI, and a GPIO line census, plus the
  static harnesses in `tools/probe/`.
- Non-resetting USB stateproof autoscript
  (`payloads/autoscript.stateproof.txt`) and the v8 evidence set.
- Install prefix on `/mtd_rwarea/apdat/opt` with a static `lsblk`
  (`docs/research/21`, `tools/install/`).
- USB-less persistence for the prefix (`docs/research/22`).
- Static key-only Dropbear SSH on `:2222` (`docs/research/23`,
  `payloads/root_boot.opt-block.sh`) with build, live, and cold-boot evidence.
- Publication audit (`PUBLICATION_AUDIT.md`).

### Changed

- `root_boot.sh` appends `/mtd_rwarea/apdat/opt/bin` to `PATH` and runs the
  opt/SSH block after the boot firewall.
- Documented the vendor `chmod 777 -R /mtd_apdat` at `run.sh:587`; the SSH hook
  uses a tmpfs `/root` to survive it.
- Third-party notices cover Dropbear and Zig.
- Version 0.2.0.

### Fixed

- Normalized the placeholder production code in the NVM format document to
  `TW000000000000`.

## 0.1.1 - 2026-11-05

### Added

- Runtime NFSB research: the inner SquashFS at offset `0x1000` mounts directly
  with the stock `squashfs` driver, without the `nfsb` verifier or dm-verity.
- `payloads/nfsb_raw_mount.sh` for a read-only mount of an NFSB partition.
- Runtime NFSB evidence for the pristine mount, the modified-block verity
  failure, and the direct SquashFS mount.
- Partition and NVM clarification: `misc` is p9, `nvm_dat` is p11, and the
  SAM wrapper uses partition ID 9.

### Changed

- Clarified that the runtime raw mount does not defeat the boot-time NFSB
  verifier. A modified NFSB image still cannot boot or flash.
- Test count is 40.

## 0.1.0 - 2026-10-30

First public, sanitized release.

### Added

- Verified USB autorun root path (`tools/autoroot_usb.py`,
  `payloads/autoroot.sh`, `payloads/autoroot.txt`).
- Persistent root hook (`payloads/persist_root.sh`) using
  `/mtd_rwarea/apdat/customer_env.sh`.
- Public research documents for the XBoot/ATF boot chain, flash layout,
  `TIMG`/`PIMG`/`NFSB` firmware container, NVM format, USB autorun, hardware
  `SERV.U`, JointSpace, SAM, channel maps, and network telemetry.
- Guides for firmware acquisition/extraction, USB autoroot, persistent root,
  restore, SAM export/import, and testing.
- Curated, redacted evidence for v1-v8 (including the persistent boot) and the UMFG partition slices.
- Glossary and ADRs for the two USB workflows, the persistence hook, evidence
  redaction, and public-release structure.

### Changed

- Removed the hardcoded JointSpace application secret; pairing now reads
  `PHILIPS_APP_SECRET` or `PHILIPS_APP_SECRET_FILE`.
- Replaced real device identifiers and private addresses with documentation
  ranges.
- Corrected stale claims: rootfs p20, pstore p36, `apdat` p31, 40 partitions,
  XBoot (not an interactive U-Boot), `tvtype: consumer` userspace lock, and the
  distinction between container MD5 and inner `NFSB` RSA/SHA-256.
- Renamed `payload/` to `payloads/` and split `usbdump/` into `samples/` and
  `evidence/`.

### Removed

- Raw firmware packages, extracted vendor filesystems, raw packet captures,
  multi-megabyte logs with device identifiers, duplicate vendor dumps, private
  keys, and live pairing credentials.
