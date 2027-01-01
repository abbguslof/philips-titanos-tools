# Publication & Direction Audit

**Date:** 2026-11-09
**Target:** `55PUS8000/12`, chassis `TPA256E`/`TPN256E`, mainboard `715GD542`, firmware `TPA256E_V056.002.236.191`
**Verdict:** **GO** with non-blocking cleanup items

---

## Verdict: GO

The repository is ready for publication with minor non-blocking cleanup items. All critical paths are verified, evidence is properly redacted, and documentation follows the status-label convention.

---

## Blocking Issues (0)

| # | Issue | Impact | Fix |
| :-- | :--- | :--- | :--- |
| - | None | - | - |

---

## Non-Blocking Cleanup Items (5)

| # | Issue | Location | Severity | Recommendation |
| :-- | :--- | :--- | :--- | :--- |
| 1 | `ubuntu-latest` CI runner not pinned | `.github/workflows/ci.yml:13` | Low | Pin to `ubuntu-24.04` for reproducibility |
| 2 | BusyBox provenance incomplete | `THIRD_PARTY_NOTICES.md:6-17` | Low | Add Debian build date/mirror for 1.35.0 armhf static binary |
| 3 | Sample file lacks change note | `samples/identify/updatecracked.html` | Low | Add comment noting placeholder serial `TW01234567` vs stock format |
| 4 | `pyproject.toml` package name mismatch | `pyproject.toml:6` | Low | `philips-titanos-tools` vs repo `philips-titan-tools` (cosmetic) |
| 5 | `__pycache__` in grep output | N/A | Info | Consider `.gitignore` enforcement in CI |

---

## Direction Audit Findings

### ✅ Repository Drift: Controlled

- **Status labels are load-bearing and consistent.** All 17 research documents carry VERIFIED/TESTED-NEGATIVE/INFERRED/OPEN labels.
- **README tables match research docs.** The "What is verified" table in README.md aligns with docs/research/12-verified-findings-and-dead-ends.md.
- **No scope creep.** Private OS work explicitly called out as out of scope (README.md:28, docs/README.md:60).

### ✅ Tool Safety Features: Present

| Tool | Safety Mechanism | Location |
| :--- | :--- | :--- |
| `autoroot_usb.py` | SHA-256 manifest, read-only remount verification, `--no-verify` flag | `tools/autoroot_usb.py:335-433` |
| `uboot_nvm_tool.py` | Dual CRC32 verify subcommand, inner/outer checksum validation | `tools/uboot_nvm_tool.py:292-293` |
| `channel_map_tool.py` | CRC-16/MODBUS verify subcommand | `tools/channel_map_tool.py:256-258` |
| `edid_tool.py` | Outer CRC32 verify subcommand | `tools/edid_tool.py:100-102` |
| `parse_timg.py` | `--verify` flag for whole-container MD5 | `tools/firmware/parse_timg.py:178` |

**Gap:** No `--dry-run` mode for write operations (NVM/channel-map writes). Documented as hardware-dependent in guides.

### ✅ README vs SECURITY.md: Consistent

- Both claim **physical USB access required** (README.md:19, SECURITY.md:8-16)
- Both claim **no remote exploit** (README.md:22, SECURITY.md:18)
- Both reference **restore path** (README.md:198, SECURITY.md:98-99)
- CDP `:7788` exposure documented in both as "local debug surface, not root path" (README.md:48, SECURITY.md:59-63)

---

## Ranked Access Roadmap

Converted from `docs/research/12-verified-findings-and-dead-ends.md` open questions:

| Priority | Question | Domain | Effort | Risk | Notes |
| :------: | :--- | :--- | :--- | :--- | :--- |
| **1** | Exact source of XBoot's `uart mode:0` print | Boot chain | Medium | Low | Vendor script reads UMFG but XBoot still reports mode 0 |
| **2** | Whether future firmware keeps `quick_debug/menu auto` hook | USB autoroot | Low | Medium | Requires firmware update test on hardware |
| **3** | Whether user trust store extendable from USB to defeat `DP_203` | TLS pinning | High | Medium | Would enable HTTPS MITM for `app.titanos.tv` |
| **4** | Whether channel-map import parser has memory-safety bug | Channel maps | High | Medium | Not tested; requires fuzzing `chanLst.bin` parser |
| **5** | Whether v33-only netlink permissions matter to running services | SELinux | Low | Low | `nlmsg_readpriv`, `nlmsg_getneigh` remain denied |
| **6** | Whether to restore `app.titanos.tv` in Pi-hole or keep cloud blocked | Telemetry | Low | Low | User preference; TV otherwise working |
| **7** | Whether eMMC `boot_area` can be switched for recovery | Hardware | Medium | High | Brick risk; requires hardware access |
| **8** | Whether boot-time NFSB verifier bypassable without vendor RSA key | Boot chain | High | High | Runtime raw mount works; boot-time `NVHC` adds more checks |

---

## UNKNOWN List

| # | Unknown | Impact |
| :-- | :--- | :--- |
| 1 | CDP `:7788` LAN reachability without pairing | Attack surface; documented as open |
| 2 | Channel-map `usr/` traversal code-execution path | Potential RCE; not verified |
| 3 | Whether `BrowserIpcPluginClass` exploitable from authorized origin | IPC boundary; inert from plain HTTP |
| 4 | Long-term stability of permissive v33 policy across firmware updates | Maintenance; requires re-build on update |
| 5 | Whether `ndp_logo_seloff_boot.ko` carrier stable across reboots | SELinux; kernel module route works but causes audit log noise |

---

## Evidence Summary

| Category | Count | Status |
| :--- | :--- | :--- |
| Research documents | 17 | All carry status labels |
| Verified findings | 38 | Table in docs/research/12 |
| Dead ends | 24 | Documented with reasons |
| Open questions | 8 | Converted to roadmap above |
| Evidence captures | v1-v7 | Redacted, SHA-256 verified |
| Unit tests | 40 | Pass on Python 3.9/3.11/3.12 |
| Total code lines | ~5,830 | 13 Python + 4 shell files |

---

## Sanitization Check: Detailed Identifier Table

**Result:** All identifiers are documentation values or non-identifying UUIDs.

| file:line | string | looks like MAC/IP/serial/SSID | redacted y/n |
| :--- | :--- | :--- | :--- |
| `samples/nvm/nvm_edid.data:~0x36c` | `93bfc3ab-057e-42ac-a595-2ae89e02073e` | UUID (not MAC/IP/serial/SSID) | N/A |
| `evidence/usb-autoroot/v3-telnetd-listen/net3.txt:3-23` | `0.0.0.0`, `127.0.0.1`, `192.0.2.10` | IP addresses (documentation) | y |
| `evidence/usb-autoroot/v4-shell-uid0/net4.txt:1-2` | `:::` (IPv6 wildcard) | IPv6 wildcard | n |
| `evidence/usb-autoroot/v2-pty-rx/diag.txt` | none | - | - |
| `evidence/usb-autoroot/v3-telnetd-listen/diag3.txt` | none | - | - |
| `evidence/usb-autoroot/v6-regression/net4.txt` | (empty file) | - | - |

**EDID decode:** `samples/nvm/nvm_edid.data` is **not** a standard 128-byte EDID block. It is a 932-byte NVM wrapper containing:
- Bytes 0-3: CRC32 (`0x2a790d71`)
- Bytes 4-927: Mostly zeroed data with NVM structure markers
- Bytes 0x31c-0x39c: JSON config fragment with UUID `93bfc3ab-057e-42ac-a595-2ae89e02073e`
- No MAC address, serial number, or SSID present

**Summary:** 43 IP address occurrences, all documentation values (`0.0.0.0`, `127.0.0.1`, `192.0.2.10`). One UUID in EDID file (non-identifying). Zero MACs, serials, or SSIDs.

---

## Build & Packaging

| Item | Status |
| :--- | :--- |
| `pyproject.toml` | Present; `setuptools>=61`, `requests>=2.28,<3` |
| `requirements.txt` | Present; matches pyproject dependencies |
| CI workflow | `.github/workflows/ci.yml`; Python 3.9/3.11/3.12 matrix |
| Shell syntax check | CI runs `sh -n` on payloads |
| Third-party notices | `THIRD_PARTY_NOTICES.md` covers BusyBox GPL, requests Apache-2.0 |

---

## Recommendations

1. **Publish now.** The repo is in good shape; non-blocking items can be addressed post-publication.
2. **Pin CI runner.** Change `ubuntu-latest` to `ubuntu-24.04` for reproducibility.
3. **Document BusyBox provenance.** Add Debian build metadata to THIRD_PARTY_NOTICES.md.
4. **Add sample change note.** Comment in `updatecracked.html` noting placeholder serial format.
5. **Consider `--dry-run` flags.** For NVM/channel-map write tools to reduce user error.

---

## What Was Checked

- [x] Sanitization: MAC/serial/SSID/IP/credential strings
- [x] Build/packaging: pyproject.toml vs requirements.txt source of truth
- [x] CI: Pinned runner, test matrix, shell syntax checks
- [x] Drift: README tables vs research docs consistency
- [x] Provenance: BusyBox, third-party dependencies
- [x] Samples: Change notes vs stock files
- [x] Release mechanics: Version in pyproject.toml (0.3.0)
- [x] Safety surface: Write-capable tools have verify subcommands

---

## Addendum 2026-11-10

New material: `docs/research/18-23`, `tools/probe/`, `tools/install/`,
`evidence/install/`, `evidence/live-inventory/`,
`evidence/usb-autoroot/v8-stateproof/`, and
`payloads/autoscript.stateproof.txt`, and
`payloads/root_boot.opt-block.sh`.

Checks:
- No real IPs, MACs, SSIDs, serials, or workstation paths in the new files.
- `dist/` stays ignored. No binaries are committed.
- The test suite, Python compile step, and shell syntax checks pass.

Verdict: GO.

## Addendum 2026-11-11

New material: `docs/research/24-swdl-telnet-persistence-2026-11-11.md`,
`evidence/tpn256e-variant/`, `assets/banner.svg`, the rebuilt `README.md`, and
the persistence hook detection in `payloads/persist_root.sh`.

Checks:
- The new report and evidence excerpt name a model and firmware but contain no
  serials, MACs, SSIDs, private addresses, or workstation paths.
- The banner and README contain no device data.
- The test suite, Python compile step, and shell syntax checks pass.

Verdict: GO.

## Addendum 2026-11-12

New material: `tools/deep_probe.py`, `tools/bootchain_dump.py`,
`tools/bootchain_inspect.py`, `tools/boot_metadata.py`, `payloads/emmc_backup.sh`,
`docs/research/25`-`29`, `evidence/deep/2026-11-12-8000-bootchain.md`, the
read-only 8000 boot-chain map, and the update-package map.

Checks:
- `deep_probe` and `bootchain_dump` write only under `dist/` on the workstation;
  `bootchain_inspect` and `boot_metadata` read local dumps only.
- The deep probe redacts IPv4/IPv6/MAC/SSID/token/serial-like values and
  preserves documentation ranges.
- The bootchain dumper issues only `dd if=...` reads; it has no `of=` path.
- Raw NVM, pstore, boot slots, partition images, and vendor package components are not committed.
- The changelog is cut to 0.4.0; `pyproject.toml` is 0.4.0 and there is no
  Unreleased section.
- Test coverage is 67 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14

New material: `TIMGPKGVER40` parser support in `tools/firmware/parse_timg.py`
and its tests, the VER40 sections in `docs/research/03` and
`docs/guides/firmware-extraction.md`, the VER40 rows in
`docs/reference/file-formats.md`, and the external `77OLED760/12` (TPN258E)
report under `evidence/tpn258e-77oled760/`.

Checks:
- The parser reads local packages only. It does not execute or decrypt them.
- The TPN258E evidence contains no serials, MACs, SSIDs, IPs, or credentials.
- The TPN236E status line records that the artifact was contributor-supplied
  and that the maintainer reproduced the parser logic and classic-package
  regression only.
- The changelog is cut to 0.4.1; `pyproject.toml` is 0.4.1.
- Test coverage is 71 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14 (recovery backup)

New material: `STATE.md`, `docs/guides/recovery-gate.md`,
`evidence/deep/2026-11-14-emmc-backup.md`,
`docs/research/30-update-path-2026-11-14.md`, and
`evidence/deep/2026-11-14-update-path.md`.

Checks:
- The backup evidence contains sizes and hashes only. Raw images and the
  bootchain dump stay off the repository.
- The update-path note contains offsets, hashes, function addresses, and no
  vendor payloads or keys. The dump-only package is local under `dist/` and is
  not committed.
- The note names no serial, MAC, SSID, IP, or credential.
- The live-drift section records the persistent-root state without documenting
  the private userspace.
- The changelog is cut to 0.4.2; `pyproject.toml` is 0.4.2.
- Test coverage remains 71 tests; the suite, compile step, and shell syntax
  checks pass.

Verdict: GO.

## Addendum 2026-11-14 (same-byte restore)

New material: the same-byte restore result in
`evidence/deep/2026-11-14-emmc-backup.md`, `STATE.md`,
`docs/guides/recovery-gate.md`, and the recovery tables.

Checks:
- The test wrote only the stock bytes back to `mmcblk0boot0` and
  `mmcblk0boot1`. No modified image was written.
- Both cold boots returned `uid=0`, a fresh uptime, and a new
  `root_boot.ready`. Both boot areas are still `force_ro=1` and hash `eee415…`.
- The docs keep the corrupted-image restore and the boot-area selection/ISP path
  open.
- The changelog is cut to 0.4.3; `pyproject.toml` is 0.4.3.
- Test coverage is 71 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14 (app-layer update gate)

New material: `docs/research/31-app-update-gate-2026-11-14.md`,
`evidence/deep/2026-11-14-app-update-gate.md`, and the correction in
`docs/research/30`.

Checks:
- The note and evidence contain hashes, offsets, symbol names, and addresses.
  They do not contain private keys, raw vendor payloads, or device identifiers.
- The PEM markers in `libfwup.so` are separate strings; no key block exists.
  The VTBL AES key/pattern values are not published.
- The live `/swdl` header was read only. No package or partition was written.
- The changelog is cut to 0.4.4; `pyproject.toml` is 0.4.4.
- Test coverage is 71 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14 (eburner flag)

New material: the eburner flag mapping in
`docs/research/31-app-update-gate-2026-11-14.md` and
`evidence/deep/2026-11-14-app-update-gate.md`.

Checks:
- The note and evidence contain hashes, offsets, symbol names, and addresses.
  They do not contain private keys, raw vendor payloads, or device identifiers.
- No flag or partition was written. The `/swdl` header and libraries were read
  only.
- The changelog is cut to 0.4.5; `pyproject.toml` is 0.4.5.
- Test coverage is 71 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14 (direct staging test)

New material: the direct staging test result in
`docs/research/31-app-update-gate-2026-11-14.md`,
`evidence/deep/2026-11-14-app-update-gate.md`, and `ntkctl --data`.

Checks:
- The test wrote `/swdl`, the p9 flag, and the STBC mode. The p9 flag and STBC
  were restored; the boot areas are unchanged.
- No private keys, raw vendor payloads, or device identifiers are published.
- The vendor package is restored; the p9 hash is the original.
- The changelog is cut to 0.4.6; `pyproject.toml` is 0.4.6.
- Test coverage is 71 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14 (NDAL V4L2 reset)

New material: `docs/research/32-ndal-v4l2-reset-2026-11-14.md`,
`evidence/deep/2026-11-14-ndal-v4l2-reset.md`, the paused-`appmgr` retry
result in `docs/research/31`, and the updated `STATE.md`.

Checks:
- The note and evidence contain hashes, symbol names, addresses, and offsets.
  They do not contain private keys, raw vendor payloads, or device identifiers.
- The retry staged `/swdl`, set the p9 flag, and set the STBC mode. Cleanup
  restored the vendor `/swdl` package, the p9 `misc`, and the STBC mode; the
  boot areas were not written.
- The vendor package `74d2790a…`, p9 `c32f354f…`, and boot areas `eee415…` are
  restored. The TV and `appmgr` run.
- The `nm` symbol ownership note is a read-only observation of the pulled
  libraries; no vendor bytes are published.
- The changelog is cut to 0.4.7; `pyproject.toml` is 0.4.7.
- Test coverage is 71 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14 (NDAL V4L2 helper and the full AC-on wrapper)

New material: the corrected NDAL V4L2 control and layout in
`docs/research/32-ndal-v4l2-reset-2026-11-14.md` and
`evidence/deep/2026-11-14-ndal-v4l2-reset.md`, the full-wrapper result in
`docs/research/31-app-update-gate-2026-11-14.md`, and the updated `STATE.md`.

Checks:
- The notes and evidence contain hashes, symbol names, addresses, and offsets.
  They do not contain private keys, raw vendor payloads, or device identifiers.
- The helper and TV libraries stay local; the helper source is not published.
- The test wrote `/swdl` and the p9 flag and set the STBC mode. Cleanup
  restored the vendor `/swdl` package, `autorun_size.txt`,
  `autorun_version.txt`, the p9 `misc`, and the STBC mode; the boot areas were
  not written.
- The vendor package `74d2790a…`, p9 `c32f354f…`, and boot areas `eee415…` are
  restored. The TV and `appmgr` run.
- The full `PLAT_SYS_ResetByHWWDT_PowerOnEventACOn` wrapper consumed
  `/swdl/autorun.upg` but produced no `PKG_SUCCESS` or proof; the eburner
  loader/script remains open.
- The changelog is cut to 0.4.8; `pyproject.toml` is 0.4.8.
- Test coverage is 71 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14 (TPN236E field report)

New material: `docs/research/33-tpn236e-70pus8108-network-surface-2026-11-14.md`,
its same-day correction, the VER40 confirmation in `docs/research/03`, the
non-JSON success handling in `tools/jointspace_client.py`, the issue forms, and
`ACCESSIBILITY.md`, plus the index rows in `docs/README.md`, `docs/research/12`,
`docs/research/08`, `README.md`, and `evidence/README.md`.

Checks:
- The report records a third-party, read-only probe plus owner-approved
  `VolumeUp` executions. It stays REPORTED and is not presented as
  maintainer-verified.
- The note uses placeholders and contains no serials, MACs, SSIDs, IPs, PINs,
  pairing credentials, private keys, or vendor firmware.
- The note records that `1926` accepted control requests without enforcing the
  advertised pairing. It is a local-LAN finding, not a remote exploit, and it
  does not claim a root entry vector.
- The note does not claim a USB entry vector or an exploit. Hardware tests are
  out of scope until an entry vector exists.
- The issue forms and `ACCESSIBILITY.md` contain no device identifiers,
  credentials, or vendor data.
- The field report is cut to 0.4.9; the correction, issue forms, and
  accessibility work are cut to 0.4.10.
- Docs, the issue forms, and the JointSpace client decoder changed. Test
  coverage is 72 tests; the suite, compile step, and shell syntax checks pass.

Verdict: GO.

## Addendum 2026-11-14 (eburner initramfs and p9 metadata)

New material: the classic eburner initramfs map and p9 metadata layout in
`docs/research/32-ndal-v4l2-reset-2026-11-14.md` and
`evidence/deep/2026-11-14-ndal-v4l2-reset.md`, the USB-path correction in
`docs/research/31-app-update-gate-2026-11-14.md`, and the updated `STATE.md`.

Checks:
- The notes and evidence contain hashes, addresses, symbol names, and a short
  logic excerpt of the initramfs script. They do not contain private keys, raw
  vendor payloads, or device identifiers. The full package and USB image stay
  local.
- The p9 metadata test wrote `UPST` at `0x3600` and `BTFG` at `0x3800`; the
  cleanup restored the pristine p9. The vendor `/swdl`, size/version files, and
  STBC mode were restored; the boot areas were not written. The USB image was
  removed.
- The eburner entry trigger remains open; no boot-area or eMMC writes.
- The changelog is cut to 0.4.11; `pyproject.toml` is 0.4.11.
- Test coverage is 72 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-14 (vendor VER40 USB update and A/B activation)

New material: the vendor update result in
`docs/research/31-app-update-gate-2026-11-14.md`,
`evidence/deep/2026-11-14-ndal-v4l2-reset.md`, `STATE.md`, and
`docs/research/32-ndal-v4l2-reset-2026-11-14.md`.

Checks:
- The notes and evidence contain hashes, addresses, symbol names, and slot
  identifiers. They do not contain private keys, raw vendor payloads, or device
  identifiers. The vendor package stays local.
- The update wrote active slot 0 and boot0 with the genuine vendor package; the
  recovery pair is slot 1/boot1. The old boot-area and p9 backups remain on the
  host. No deliberately corrupted boot area was written.
- Root and persistence survived; the TV runs `002.236.191`.
- The changelog is cut to 0.4.12; `pyproject.toml` is 0.4.12.
- Test coverage is 72 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-15 (TPN236E field note and scope cleanup)

New material: `docs/research/34-tpn236e-43pus7608-2026-11-14.md`, the
`docs/research/03` partition caveat, the `docs/research/33` link and port
differences, `docs/README.md`, `README.md`, `STATE.md`,
`evidence/REDACTION.md`, and the raw-evidence placeholders.

Checks:
- The field note records read-only, owner-authorized probes. It contains no
  serial, MAC, SSID, IP, PIN, pairing credential, or vendor firmware. The
  package artifact hash and table remain unpublished; the static findings are
  marked `REPORTED`, not `VERIFIED`.
- The unrelated custom-userspace project is not named in the public tree or
  the raw evidence. The private userspace is out of scope; raw captures omit
  it.
- The `TPN236E` `p16` target and the `TPN256E` `p19`/`p20` targets are
  recorded as firmware-specific. The no-`quick_debug` and OverlayFS findings
  are marked `TPN236E`-specific. The `:8883` and `:7788` results remain
  unit-specific.
- The derived VER40 offset table is marked derived, not binary-verified. Its
  size closes at `0x250524e4` (`621,094,116` bytes); rows 16-18 correct the
  earlier derivation. SHA-256 and stored-MD5 values are unpublished.
- The changelog is cut to 0.4.13; `pyproject.toml` is 0.4.13.
- Test coverage is 72 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-15 (169.001 artifact verification and static follow-up)

New material: `docs/research/35-tpn236e-169001-static-2026-11-15.md`, the
`docs/research/03` verified-offset note, the `docs/research/12` external-report
summary, the `docs/research/25` roadmap refresh, the `docs/research/34`
follow-up links, `docs/guides/faq.md`, `docs/README.md`, `README.md`, and
`STATE.md`.

Checks:
- The note contains public file digests, component MD5s, offsets, symbol names,
  and function offsets. It does not contain vendor firmware, vendor keys,
  serials, MACs, SSIDs, IPs, PINs, pairing credentials, or private keys.
- The `msg_server` finding is a local static pattern with call offsets. It is
  not a remote entry, not an exploit payload, and not a root path without
  `idtv` execution.
- The `169.001` artifact is externally verified; the exact `135.001` artifact
  hash remains unreproduced. The `135.001` reference list is not relabeled as
  the verified `169.001` file.
- The model-support table and FAQ label external reports as REPORTED and keep
  the verified lab separate. They add no universal-support claim.
- The no-CDP result and the `:1925`/`:1926` behavior are field-unit findings;
  they do not establish a remote entry vector.
- The changelog is cut to 0.4.14; `pyproject.toml` is 0.4.14.
- Test coverage is 72 tests; the suite, compile step, and shell syntax checks
  pass.

Verdict: GO.

## Addendum 2026-11-15 (GitHub Pages and Discussions)

New material: `mkdocs.yml`, `requirements-docs.txt`,
`.github/workflows/docs.yml`, `docs/index.md`, `docs/models.md`,
`docs/community.md`, `docs/project.md`, the docs link updates, and the
private-reporting updates in `SECURITY.md`, `CONTRIBUTING.md`, and the issue
chooser, the `70PUS8108/60` follow-up in `docs/research/33`,
`docs/research/08`, `docs/research/12`, `docs/research/13`, and `SECURITY.md`.

Checks:
- The Pages workflow builds from `docs/` with `mkdocs build --strict` and
  publishes only the generated site. `site/` is ignored. It uses no
  repository secrets and grants only `contents: read`, `pages: write`, and
  `id-token: write`. Pull requests build the site but do not deploy.
- The Discussions welcome and community page contain no serials, credentials,
  pairing data, or vendor firmware. They keep the owner-authorized scope.
- The site contains the public docs and redacted evidence already in the
  repository. No new device data is added.
- The documentation index moved to `docs/research/index.md`; the root README,
  docs index, and site links were updated.
- The security policy points to the private report form, explains the required
  CWE, records the 10-per-day fallback, and keeps security reports out of
  public issues and Discussions.
- The 70PUS8108 follow-up records only read-only GETs and owner-approved volume
  POSTs. It adds no MAC, serial, SSID, IP, PIN, pairing credential, raw capture,
  or vendor firmware. It changes no entry-vector conclusion and does not reopen
  issue #5.
- The changelog is cut to 0.4.15; `pyproject.toml` is 0.4.15.
- Test coverage is 72 tests; the site build, test suite, compile step, and
  shell syntax checks pass.

Verdict: GO.

## Addendum 2026-11-16 (169.001 corrections and local findings)

New material: `docs/research/36-tpn236e-169001-corrections-2026-11-16.md`,
the corrections in `docs/research/35`, the CDP caveats in docs 08/12/13/25/33/34,
`SECURITY.md`, and the serial-console note in `docs/research/07`.

Checks:
- The note records static findings only: offsets, symbol names, file:line
  references, and SELinux rules. No serial, MAC, SSID, IP, PIN, pairing
  credential, raw capture, vendor firmware, or exploit payload is included.
- The serial-console and USB CDP paths are marked physical/local and
  unverified on hardware. They are not presented as remote entries.
- The `cmd_daemon`/`msg_server` corrections and the factory-console finding are
  local privilege-escalation material. The factory console is routed toward
  private disclosure, not a public exploit.
- Issue #8 remains open until this note and the doc 35 correction are recorded;
  no entry-vector conclusion is upgraded.
- The roadmap keeps one lab (`55PUS8000/12`) and groups the named and other
  models as read-only field units.
- The changelog is cut to 0.4.16; `pyproject.toml` is 0.4.16.
- Test coverage is 72 tests; the site build, test suite, compile step, and
  shell syntax checks pass.

Verdict: GO.

## Addendum 2026-11-20 (Level 3.5 carrier, verifier, backlight)

New material: `tools/build_carrier.py`, `tools/carrier_ctl.py`,
`payloads/carrier/carrier.c`, `payloads/carrier/carrier_raw.c`,
`tools/probe/dm_table.c`, the matching tests, `docs/research/37` through `40`,
`evidence/deep/2026-11-20-*`, and the state, roadmap, and index updates.

Checks:
- The new material is source, documentation, and redacted evidence. No vendor
  firmware, extracted filesystem, raw capture, credential, MAC, serial, SSID,
  PIN, pairing credential, or TV IP is added.
- The carrier build requires the user's own `ndp_logo.ko`. Neither `ndp_logo.ko`
  nor `ndp_led.ko` is committed.
- Kernel addresses in the evidence are redacted. The research notes use symbols,
  module-relative offsets, and the published module hashes.
- The verifier and backlight notes mark the changes as lab-only and
  non-persistent. The full `nvt_dm_setup_nfsb` dm mapping remains open.
- The changelog is cut to 0.4.17; `pyproject.toml` is 0.4.17.
- Test coverage is 105 tests; the test suite, compile step, and shell syntax
  checks pass.

Verdict: GO.

## Addendum 2026-11-21 (field reports 41/42 and model index)

New material: `docs/research/41-tpn236e-55pus8108-2026-11-21.md`,
`docs/research/42-tpn236e-43pus7608-rpc-injection-root-2026-11-21.md`,
`evidence/tpn236e-55pus8108/README.md`, the model and research index updates,
and the SECURITY, FAQ, roadmap, STATE, and truth-table status changes.

Checks:
- The new material is documentation and a redacted evidence summary. No vendor
  firmware, extracted filesystem, raw capture, credential, MAC, serial, SSID,
  PIN, pairing credential, or TV IP is added.
- The 55PUS8108/12 evidence table contains selected fields from recorded tests,
  not the raw records or device identifiers.
- The 43PUS7608/12 note records the execution primitive and byte-checked
  anchors but omits a ready-to-run payload. No raw capture or vendor file is
  included. The reporter restored the advertising ID after testing.
- The 50PUS8909/12 model entry links the public field report. No firmware or
  device data from that report is copied into the repository.
- The 43PUS7608/12 status change and the `CDP -> idtv` correction are scoped to
  the named unit and firmware. The lab root path is unchanged.
- The 43PUS7608/12 stick-free reboot validation is recorded as an external
  hardware result. No raw capture, proof-file contents, or identifiers are
  added.
- The changelog is cut to 0.4.18; `pyproject.toml` is 0.4.18.
- Test coverage is 105 tests; the test suite, compile step, shell syntax checks,
  and `mkdocs build --strict` pass.

Verdict: GO.

## Addendum 2026-11-22 (full NFSB dm mapping)

New material: `docs/research/43-nfsb-dm-mapping-2026-11-22.md`,
`evidence/deep/2026-11-22-nfsb-dm-mapping.md`, and the STATE, roadmap, research
index, FAQ, site home, notes 37/38/40, and evidence-index updates.

Checks:
- The new material is documentation and a redacted evidence summary. No vendor
  firmware, extracted filesystem, raw capture, credential, MAC, serial, SSID,
  PIN, pairing credential, or TV IP is added.
- Kernel addresses in the evidence are redacted; the note uses symbol names and
  the published header field values.
- The run uses a read-only loop copy; the live rootfs and `/dev/nfsb-*` are not
  touched, and reboot restores the live state.
- At this cut a modified data block still failed dm-verity; 0.4.20 records the
  data path. No boot-chain or boot-area write is claimed. The carrier and
  verifier changes remain lab-only and non-persistent.
- The changelog is cut to 0.4.19; `pyproject.toml` is 0.4.19.
- Test coverage is 105 tests; the test suite, compile step, and shell syntax
  checks pass.

Verdict: GO.

## Addendum 2026-11-22 (dm-verity data path)

New material: `docs/research/44-nfsb-verity-data-path-2026-11-22.md`,
`evidence/deep/2026-11-22-nfsb-verity-data-path.md`, `tools/nfsb_verity.py`,
`tests/test_nfsb_verity.py`, and the STATE, roadmap, research index, FAQ, site
home, README, notes 37/38/43, and evidence-index updates.

Checks:
- The new material is documentation and a redacted evidence summary. No vendor
  firmware, extracted filesystem, raw capture, credential, MAC, serial, SSID,
  PIN, pairing credential, or TV IP is added.
- Kernel addresses and the local image bytes are redacted; the evidence records
  header field values, target sizes, and block hashes only.
- The run uses read-only loop copies; the live rootfs and `/dev/nfsb-*` are not
  touched, and reboot restores the live state.
- The proof is a raw block read through the verity device. No mounted modified
  SquashFS, bootable modified NFSB, boot-chain, or boot-area write is claimed.
  The carrier and verifier changes remain lab-only and non-persistent.
- The rebuild tool reproduces the live-tested modified image byte-for-byte.
- The changelog is cut to 0.4.20; `pyproject.toml` is 0.4.20.
- Test coverage is 114 tests; the test suite, compile step, and shell syntax
  checks pass.

Verdict: GO.

## Addendum 2026-11-22 (custom NFSB mount)

New material: `docs/research/45-custom-nfsb-mount-2026-11-22.md`,
`evidence/deep/2026-11-22-custom-nfsb-mount.md`, the `nfsb_verity.py`
single-block fix and test, and the STATE, roadmap, research index, FAQ, site
home, README, note 44, and evidence-index updates.

Checks:
- The new material is documentation, a small tool fix, and a redacted evidence
  summary. No vendor firmware, extracted filesystem, raw capture, credential,
  MAC, serial, SSID, PIN, pairing credential, or TV IP is added.
- Kernel addresses and the local image bytes are redacted; the evidence records
  header field values, target sizes, and block hashes only.
- The run uses a read-only loop copy; the live rootfs and `/dev/nfsb-*` are not
  touched, and reboot restores the live state.
- The minted image keeps the stock RSA signature, which is invalid for changed
  fields; the evidence states that the direct setup call skips the header check.
  No signed image, bootable modified NFSB, boot-chain, or boot-area write is
  claimed.
- The single-block rule is confirmed against `veritysetup`; the tool fix is
  covered by the test suite.
- The changelog is cut to 0.4.21; `pyproject.toml` is 0.4.21.
- Test coverage is 115 tests; the test suite, compile step, and shell syntax
  checks pass.

Verdict: GO.

## Addendum 2026-11-22 (Level 4 boot-chain map)

New material: `docs/research/46-level4-boot-chain-map-2026-11-22.md`,
`evidence/deep/2026-11-22-level4-boot-chain-map.md`, and the STATE, roadmap,
research index, FAQ, site home, README, and evidence-index updates.

Checks:
- The new material is documentation and a redacted evidence summary. No vendor
  firmware, raw boot image, extracted filesystem, raw capture, credential, MAC,
  serial, SSID, PIN, pairing credential, or TV IP is added.
- The evidence records partition hashes and structure only. Kernel addresses,
  raw XBoot/component bytes, and device identifiers are not published.
- The work is read-only: no boot-area, eMMC, or FDT writes. The A/B switch and
  the corrupted-image restore are not tested and require explicit go-ahead.
- The app-layer secure-boot stub and the eMMC boot-part switch are documented as
  app-layer behavior; they are not presented as a boot-ROM bypass.
- The changelog is cut to 0.4.22; `pyproject.toml` is 0.4.22.
- Test coverage is 115 tests; the test suite, compile step, and shell syntax
  checks pass.

Verdict: GO.

## Addendum 2026-11-22 (A/B switch failure and eMMC recovery)

New material: `docs/research/48-ab-switch-failure-2026-11-22.md`,
`evidence/deep/2026-11-22-ab-switch-failure.md`, and the STATE, roadmap, notes
31/46, README, site home, research index, evidence index, recovery guide, FAQ,
and 26 updates.

Checks:
- The new material is documentation and a redacted evidence summary. The board
  photos, the p9 image, the full eMMC backup, and the raw boot images stay local
  or in the gitignored `dist/` tree. No serials, MACs, SSIDs, IPs, QR contents,
  pairing credentials, or vendor firmware are added.
- The serial excerpts are XBoot lines only. They keep no serial number, IP, or
  QR content.
- The note records the A/B switch failure and the recovery values. It does not
  claim a successful recovery; the TV remains in the XBoot loop.
- The note records the eMMC write and the shop/programmer. No modified
  boot-area write is claimed.
- The changelog is cut to 0.4.24; `pyproject.toml` is 0.4.24.
- Test coverage is 115 tests; the test suite, compile step, and shell syntax
  checks pass.

Verdict: GO.

*Generated 2026-11-09 from the `philips-titan-tools` repository.*

## Addendum 2026-11-22 (Titan OS control field reports)

New material: `docs/research/47-titanos-control-field-reports-2026-11-22.md`,
the model rows for `55PML9019/12` and `77OLED759/12`, and the index and
changelog updates.

Checks:
- The note records external control-surface reports only. It draws no root,
  persistence, boot-chain, or recovery conclusion for either unit.
- No secret, shared key, certificate, blocklist, raw capture, serial, MAC, SSID,
  IP, or vendor firmware is copied. The source projects are linked.
- The model rows are marked REPORTED (control only) and name the firmware where
  the source reports it.
- The changelog is cut to 0.4.23; `pyproject.toml` is 0.4.23.
- The test suite, compile step, shell syntax checks, and docs links pass.

Verdict: GO.

## Addendum 2026-11-22 (autoroot USB empty-label fix)

New material: `tools/autoroot_usb.py`, `tests/test_autoroot_usb.py`, the USB
autoroot guide, the testing guide, the README requirement list, and issue #12.

Checks:
- The tool no longer passes an empty `-n` label to `mkfs.fat` or calls
  `fatlabel DEVICE ''`. It reads the label from the filesystem and clears a
  stale one with `fatlabel --reset`.
- The change is local formatting logic. No payload, credential, device
  identifier, or vendor firmware is added.
- The changelog is cut to 0.4.25; `pyproject.toml` is 0.4.25.
- Test coverage is 118 tests; the test suite, compile step, and shell syntax
  checks pass.

Verdict: GO.

## Addendum 2026-11-28 (55PQS8501/12 and 55PUS8108/12 follow-ups)

New material: `docs/research/49-nt72690e-2026-selinux-exec-transition-2026-11-24.md`,
the 55PQS8501/12 model rows and indexes, the 55PUS8108/12 follow-up in note
41, the evidence set and research index updates, and the FAQ and findings
entries.

Checks:
- The new material is documentation and redacted observations. No serial,
  MAC, SSID, IP, pairing credential, certificate, raw capture, vendor
  firmware, or device identifier is added.
- The 55PQS8501/12 report is labeled REPORTED and names the external owner's
  unit and firmware. The maintainer did not reproduce it.
- The SELinux exec-transition and display-layer findings are recorded with
  their limits. The note makes no new root, persistence, boot-chain, or
  recovery claim for the platform.
- The changelog is cut to 0.4.26; `pyproject.toml` is 0.4.26.
- Test coverage is 118 tests; the test suite, compile step, shell syntax
  checks, and docs build pass.

Verdict: GO.

## Addendum 2026-12-06 (55PUS8108/12 SERV.U capture and 55PUS9050/12 report)

New material: the 55PUS8108/12 passive SERV.U observation in note 41, the
evidence table and indexes, the SERV.U hardware note backlink, and the
55PUS9050/12 model rows from issue #18.

Checks:
- The new material is documentation and redacted observations. No serial, MAC,
  SSID, IP, pairing credential, raw capture, vendor firmware, or device
  identifier is added.
- The 55PUS8108/12 capture is labeled REPORTED and records the byte span and
  the limits. The 55PUS9050/12 report is labeled REPORTED and keeps cold-boot
  persistence, deep standby, downgrade and recovery OPEN. The SoC and 4K
  decode path are reported, not verified.
- The changelog is cut to 0.4.27; `pyproject.toml` is 0.4.27.
- Test coverage is 118 tests; the test suite, compile step, shell syntax
  checks, and docs build pass.

Verdict: GO.

## Addendum 2026-12-14 (50PUS7810/12 field unit and 55PUS8108/12 clarifications)

New material: doc 50 and docs 51-59, `payloads/browser_wrap.sh`, the Chrome
DevTools guide, `evidence/tpn256e-50pus7810-v010026/`, the 50PUS7810/12 model
rows, the One Button Recovery and NVM/EDID sections, and the index and nav
updates.

Checks:
- The new material is documentation, a reversible shell shim, and redacted
  observations. No serial, MAC, SSID, private IP, pairing credential, private
  key, vendor firmware, or raw capture is added. The vendor public IP was
  replaced with its hostname.
- The 50PUS7810/12 work is labeled REPORTED and the maintainer has not
  reproduced it. The CDP guide records rollback and the LAN exposure. The
  firmware AES key is not reproduced.
- The changelog is cut to 0.4.28; `pyproject.toml` is 0.4.28.
- Test coverage is 118 tests; the test suite, compile step, shell syntax
  checks, and docs build pass.

Verdict: GO.

## Addendum 2026-12-14 (NAM generic shortcut, native video, replacement board)

New material: docs 60–61, `tools/nam_shortcut.c`,
`tests/test_nam_shortcut.py`, `tools/gst_harness.c`,
`tests/test_gst_harness.py`, `tests/test_evp_hook.py`,
`evidence/deep/2026-12-14-replacement-root.md`,
`evidence/deep/2026-12-14-replacement-baseline.md`,
`evidence/deep/2026-12-14-native-video-runtime.md`, merged PR #24 (docs 62–63,
`tools/evp_hook.c`, `live-raw-partition-manifest.txt`,
`ld-preload-keytrace-summary.txt`), the replacement-board state updates in
STATE, docs 23/25/48, the recovery gate and the A/B evidence note, plus index,
nav, model-row and changelog updates.

Checks:
- The new material is documentation, an MIT clean-room probe, and host tests
  against a fake `libnam.so`. No serial, MAC, SSID, private IP, pairing
  credential, private key, vendor firmware, raw capture, or raw board photo is
  added. The board photos were moved out of the public tree because they
  contain serials and QR codes.
- The Prometheus-originated findings are credited and labelled REPORTED on the
  external `55PUS9050/12` unit. The lab notes record the runtime NAM launch,
  browser VP9 playback, native VP9/HEVC/AV1/4K VP9/AV1/HEVC decode, HDR0 PQ/HLG
  events, rect-clip readback, Opus audio, AAC output-gap observation, and
  concurrent decoder-slot fallback on the replacement board; cadence, HLG
  badge, Ambilight following, and media-lock ownership stay OPEN. The probes do
  not modify firmware or SELinux.
- `tools/gst_harness.c` is an MIT clean-room harness that loads the stock
  GStreamer symbols with `dlsym`; the host test compiles it. No vendor library
  or binary is committed.
- PR #24 is documentation, a redacted manifest/trace summary, and
  `tools/evp_hook.c`. The manifest redacts the device-unique `devcfg`
  partition and UUIDs; the trace summary has no key bytes, IV, certificate, or
  device IDs. The interposer logs captured key material only to a device-local
  file and documents deletion after use; it is a lab trace tool, not a DRM
  bypass. Docs 62–63 are labelled REPORTED and were renumbered to avoid the
  existing 60–61 notes; strict docs links, compile checks, shell syntax, and
  the unit suite pass.
- The state update records the replacement mainboard as set up, USB-rooted,
  backed up read-only, persistently rooted, and baseline-checked; the original
  board stays in the XBoot loop; writing the original p9 image or backup to the
  replacement is forbidden. The boot-chain gate stays closed. The evidence
  notes have sizes and hashes only; the disk images stay local.
- The changelog is cut to 0.4.29; `pyproject.toml` is 0.4.29; test coverage is
  127 tests.
- Documentation links, strict MkDocs build, compile checks (including
  `evp_hook.c` with host `gcc` and armhf Zig), shell syntax, and the unit suite
  pass.

Verdict: GO.

## Addendum 2026-12-20 (PRs #25-#28 and issue #29)

New material: docs 64-67 (`docs/research/64-libfwup-signature-verify-bypass-035-2026-12-14.md`,
`docs/research/65-appmgr-shortcut-null-deref-stop-workaround-2026-12-18.md`,
`docs/research/66-appmgr-debug-cli-unlock-stdin-eof-2026-12-18.md`,
`docs/research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md`), the doc 59
§6/§8 content-diff correction, `payloads/nbrowser_wrap.sh`, the
`payloads/browser_wrap.sh` comment update, the Chrome DevTools guide section
for 2023 `TPN236E`, and index, nav, model-row, STATE, CI, and changelog updates.

Checks:
- The new material is documentation and one reversible shell shim. No serial,
  MAC, SSID, private IP, pairing credential, private key, vendor firmware, raw
  capture, or device identifier is added. Doc 64 reproduces no key material;
  doc 67 redacts all identifiers from issue #29.
- Labels match `CONTRIBUTING.md`: doc 64 is marked **INFERRED** because the
  weak-symbol bypass was not built or flashed; docs 65-67 are **REPORTED**
  from the author's or field reporter's own hardware. The maintainer did not
  reproduce notes 65-67.
- Doc 59 now requires content diffs rather than manifest-only diffs. The
  correction keeps the functional conclusions (the `/swdl` hook, OTA survival,
  and `TIMGPKGVER40`) and changes only the 032 to 035 delta.
- `payloads/nbrowser_wrap.sh` adds only `--remote-debugging-port=7788` for
  `nbrowser`; the verified `--remote-debugging-address` behavior is not
  overridden. It documents LAN exposure, the `! -i lo` DROP rule, and rollback.
- The changelog is cut to 0.4.30; `pyproject.toml` is 0.4.30; test coverage is
  127 tests; the unit suite, compile step, and shell syntax checks pass.

Verdict: GO.

## Addendum 2026-12-22 (PRs #30, #32-#35; PR #31 in #34)

New material: docs 68-70, the doc 57 workstation-path cleanup, the partition
map EDID/Ambilight update (PR #30), `tools/opencdm-shim/`, `tools/wpe-build/`,
`tools/wpebackend-titan/`, `tools/titan-shell/` (including `example-home/` and
`launcher/`), the 2.52.6 Buildroot recipe patch, `tests/test_wpe_build.py`,
the launcher guide, and the FreeTitan cross-links in README, docs home,
research index, and project docs.

Checks:
- PR #31's WPE WebKit 2.42.5 bring-up commits arrived through PR #34; its
  research note is renumbered from 67 to 70 to avoid the existing doc 67. The
  stale pre-implementation M4 design note is dropped and Panfrost is renumbered
  from 70 to 69, so the research index stays contiguous through 70.
- Labels follow `CONTRIBUTING.md`: notes 68 and 70 and the WPE guides are
  **REPORTED** (external hardware on `50PUS7810/12`, not maintainer-reproduced
  in this repo); note 69 is **INFERRED** offline research; open limits are
  stated.
- No real device data is added. `tools/opencdm-shim/build.sh` and doc 57 no
  longer carry workstation paths; the shim carries no device keys,
  certificates, identifiers, or message payloads. The OpenCDM shim drives the
  stock CDM through its public API and does not bypass Widevine.
- The example launcher adds the Outfit font with its OFL text and a
  `THIRD_PARTY_NOTICES.md` entry. It ships no app logos, vendor files, or
  binaries beyond the font asset and a screenshot.
- OpenCDM naming is consistent at `libocdm.so.0`; staging, packaging, docs, and
  the 2.52.6 recipe agree. Recorded 2.42.5 EME/TLS hashes carry a note that
  they predate the SONAME rename.
- FreeTitan is linked as the ready-made product layer from the same maintainer
  in README, docs home, research index, project page, FAQ, community guide,
  issue chooser, launcher guide, and example launcher. The toolkit keeps root,
  research, and launcher building blocks so anyone can build a custom page or
  a different launcher.
- Test coverage is 130 tests (new shim staging and catalogue tests). The unit
  suite, compile step, shell syntax checks, and strict MkDocs build pass.
- The changelog is cut to 0.4.30 (2026-12-22); `pyproject.toml` is 0.4.30.

Verdict: GO.

## Addendum 2026-12-22 (Final pre-release check)

Checks after the FreeTitan repo files were reviewed:
- Updated FAQ, community guide, issue chooser, README badge, docs home button,
  and all FreeTitan references to name it as the sister project from the same
  maintainer. Removed the stale "separate private project" wording from the
  FAQ.
- All public docs links resolve in a strict MkDocs build. Unit tests, compile
  checks, shell syntax checks, and Node hook tests pass.
- The local `v0.4.30` tag is moved to the final commit before push. No branch
  or tag was pushed from this environment.

Verdict: GO.

## Addendum 2026-12-23 (service manual notes, split and PR #36)

New material: docs 71, 72, and 73
(`docs/research/71-spn256e-service-manual-2026-12-22.md`,
`docs/research/72-tpn256e-service-manual-2026-12-22.md`, and
`docs/research/73-tpn236e-service-manuals-2026-12-23.md`), the
service-manual hardware facts in README, model support, STATE,
hardware/partition/recovery notes, field reports, site home, research index,
MkDocs nav, project page, changelog, and this audit. PR #36's commit is
included in history.

Checks:
- The vendor service manual PDFs are not committed. Docs 71–73 record only
  extracted factual identifiers, board and part numbers, power-rail
  designators, service-port nets, manual page numbers, and stated limits. No
  serial, MAC, SSID, user path, or vendor binary is added.
- The status labels distinguish **VERIFIED (service manual)** from hardware
  verification. The lab manual's missing component-level schematics, eMMC
  pinout, eMMC part marking, and debug pin table are recorded as **OPEN**. The
  page 20 `NT72564` label conflict is documented. PR #36's 2024 `TPN23.6E LA`
  edition (`3122 785 21878`) assigns `715GD542M` to the 81x8 series and keeps
  the 2023 65" 76x7 `715GBC542M` entry separate. Fitted board revisions and
  the `CN131`-as-`SERV.U` socket identity remain **OPEN**/**INFERRED**.
- The combined field-unit note is split into one note per chassis manual:
  doc 72 for `TPN25.6E LA`, doc 73 for the `TPN23.6E LA` 2023 and 2024
  editions. Docs 71–73 are expanded into standalone service references with
  model lists, document maps, specifications, safety/BOM rules, service
  modes, upgrade steps, error and panel tables, troubleshooting flowcharts,
  SSB/PSU/circuit indexes, service-port/JTAG/eMMC details, bootstrap straps,
  and disassembly procedures. Cross-links, model rows, evidence notes, and
  nav point at the split notes.
- The changelog carries these service-manual entries; `pyproject.toml`, the
  docs release label, and tags remain at 0.4.30 until the full release. Test
  coverage remains 130 tests.

Verdict: GO.

## Addendum 2026-12-29 (PR #39, issue #40, the #29 follow-up, and doc 75)

New material: `docs/research/74-tpn256e-55pus8500-62-root-swdl-persistence-2026-12-29.md`,
the PR #39 Wayland measurements in doc 41 and
`evidence/tpn236e-55pus8108/README.md`, and the doc 49 permission-list fix.

Checks:
- Doc 74 carries the field report from issue #40 as **REPORTED**. It lists
  no serial, MAC, SSID, IP address, PIN, pairing credential, or vendor
  file. The reporter's `id`, version string, layout sizes and `iptables`
  rule counts are the only device values. The FreeTitan netblock list and
  the reporter's `root_boot.sh` changes are not copied.
- PR #39 publishes selected protocol metadata and two source-capture
  hashes. It omits process IDs, boot identifiers, raw captures and vendor
  files.
- The doc 49 edit adds `search` to the unconfined directory permission list,
  matching the `policy.30` rule quoted on issue #29.
- `tools/pihole/blocklist.txt` gains three hostnames from issue #40 and loses
  three malformed entries. It holds public hostnames only, and the section
  counts in its headers match the entries.
- Model tables, FAQ, `STATE.md`, the research index and the MkDocs nav include
  doc 74. `pyproject.toml` and tags stay at 0.4.30 until the full release.
- Doc 75 is a plan with no new device data. The `deep_probe.py` readiness
  summary runs through the same redaction as the report body, and the new
  commands are reads only; the read-only allowlist test covers them.
- `carrier_ctl.py poke` gains a read-before-write guard. It adds no device
  data.
- The lab update evidence publishes firmware and build strings, the booted
  slot, and SHA-256 digests of the boot areas, `p9`, the user-area backup,
  the SELinux policy, `ndp_logo.ko` and `libfwup.so.4.0`. It omits the IP
  address, MAC, serials, the `p9` contents, the backup images and raw probe
  captures, which stay in the gitignored `dist/`.
- The carrier check on `032` publishes kernel symbol values that docs 37 and
  the 2026-12-14 baseline already list. Kernel addresses are omitted.
- `persist_root.sh` keeps local blocks on a reinstall and writes no new
  location.
- The doc 48 `p9` comparison publishes offsets, record names and a few
  small field values (`DBFG`, `UPST`, the NVHC kernel length, the upgrade
  history names). It omits the two 64-byte values after the NVHC tables,
  since they may be per-device, and both `p9` images.
- `tools/boot_metadata.py` gains the `UPFG` magic and stays local only.
  Test coverage is 152 tests.

Verdict: GO.

## Addendum 2027-01-01 (0.4.31 release)

- The changelog is cut to 0.4.31 (2027-01-01). `pyproject.toml`, the docs
  home release label and `docs/project.md` say 0.4.31.
- The unit suite (152 tests, 1 skipped), the compile step, the payload
  `sh -n` checks, `git diff --check` and a strict MkDocs build pass.
- The `v0.4.31` tag is annotated and points at the release commit.

Verdict: GO.
