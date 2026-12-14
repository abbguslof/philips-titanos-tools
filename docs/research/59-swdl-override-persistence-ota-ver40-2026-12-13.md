# 59 — `/swdl` override hook: root persistence that survives OTA, and TIMGPKGVER40 (V056.010.032/035.001)

Date: 2026-12-13
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS.
Firmware builds referenced: V056.010.026.001 (2026-07-01), V056.010.032.001
(2026-10-20), V056.010.035.001 (2026-11-27). All findings are from the author's
own unit under authorized research. No device identifiers, firmware binaries, or
keys are reproduced here (ADR 0001/0004/0005/0007).

## 1. Verdict

From **V056.010.032.001** onward, `run.sh` **no longer sources
`/mtd_apdat/customer_env.sh`** — the persistence hook of ADR 0003. This is *not*
an anti-modding change: the same `run.sh` still sources `run_custom.sh` →
**`run_custom_impl.sh`**, a stock, general-purpose override hook keyed on the
writable **`/swdl`** (`sw_dl`) ext4 partition, and that hook is **byte-identical
on 026, 032 and 035**. It is a cleaner, more powerful persistence/override
surface than `customer_env.sh`, and a full root toolkit migrated onto it
**survived a live over-the-air update from 026 to 035 with no re-root**.

## 2. The `/swdl` override hook (`run_custom_impl.sh`)

Boot chain in `/mtd_apexe/board/run.sh`: line ~78 `source ./run_custom.sh`, line
~79 `run_custom_main` → `run_custom.sh` → `run_custom_impl.sh` →
`run_custom_impl_run`.

`run_custom_impl_run` runs **as root in `initrc_t` at ≈2 s uptime** — i.e. under
the **stock enforcing SELinux policy**, before any user-supplied permissive
policy could be loaded. Keyed on files under `/swdl`, it:

- **executes** `/swdl/telnet/telnetd` (if present and executable) and
  `/swdl/ftp/tcpsvd 0 21 /swdl/ftp/ftpd -w / -A &`;
- **bind-mounts** `/swdl/*` over read-only firmware for, among others:
  `framework-daemon`, `libsocmw.so`, `libnettvp.so`, `com.tpv.opera`,
  `com.nvt.opera`, `rpc_plugins`, `mframework/webui/PHI/page`,
  `libDrmKeyClient.so`, `libTpvDrmApi.so`, control4 libs/bins, `libMatter.so`;
- applies the stock ZRAM/swap tuning (`zstd`, size by RAM tier, `swappiness=100`,
  `page-cluster=0`, `min_free_kbytes=8192`, `swapon`).

Because the entry is `initrc_t`, it holds both `load_policy` and the right to
`execute` an `unlabeled_t` file from `/swdl` under the **stock** policy. So a
single executable at `/swdl/telnet/telnetd` can re-stage an entire toolkit
(open firewall ports, load a permissive policy, start services) before the rest
of userspace is up.

## 3. Migration pattern and the OTA-survival result

A stack previously carried by `customer_env.sh` was consolidated into one
`/swdl/telnet/telnetd` master script that, at boot: loads a permissive policy;
starts the existing `root_boot.sh` (SSH + a dashboard service + a recovery
telnet); bind-mounts a `browser_env.sh` that exports `WRAPPER` so the launcher
browser runs through a shim (remote-debug port + render-tuning flags); and runs
the service-trim pass. With `customer_env.sh` renamed away — the exact 032/035
condition — a cold boot brought the whole stack up from `/swdl` alone, in
`initrc_t`, with no AVC denials.

It then **survived an OTA from 026 → 035 unchanged**: afterwards the `/swdl`
payload was intact, the stock 035 hook executed it, and SSH, both telnets, the
remote-debug port, the permissive load, the dashboard service (cactarium) and
the service-trim were all up — no USB re-root needed.

Durability caveat: the **classic**-format 032 package carries a `sw_dl`
component flagged `FORMAT-EXT4`, so a classic/USB flash *can* reformat `/swdl`;
the observed 035 **OTA** did not. Keep a copy of the payload on a partition the
update does not reformat (e.g. `/mtd_apdat`/`mtd_rwarea`), and keep USB-autoroot
as the floor — it is unchanged across these builds (`quick_debug/menu` is
byte-identical and still invoked from `run.sh`).

## 4. 032 vs 026 is a real maintenance update, not a lockdown

Manifest diff of the extracted trees: ap0 (board) ~268 changed / ~316 new / ~59
removed files; fs0 (rootfs) changed the SELinux policy, `file_contexts` and a
few runtime libs. Concrete changes include `libsocmw`, `libnettvp` (NetTV), the
AirPlay stack (new mbedtls), a hardware Widevine CDM, `weston`, new TTS voices,
and `rpc_plugins`. The SELinux `policy.30` delta adds only `moments_t` /
`moments_exec_t` (a feature app) — nothing touching
`swdl`/`telnet`/`ftp`/`exec`/`unlabeled`. The removal of the `customer_env.sh`
line is the only `run.sh` change, and the stronger `/swdl` hook was kept —
consistent with consolidation, not an anti-mod measure.

## 5. TIMGPKGVER40 (035) vs classic TIMG (026/032)

- **026 and 032 packages are "classic" TIMG**: 0x488-byte PIMG headers, payload
  length u64 at +0x08. Filesystem partitions (fs0/ap0/apext0) are **plain
  `gzip` → NFSB(0x1000) → SquashFS(LZO)** — not payload-encrypted — so
  `tools/firmware/parse_timg.py --extract <name>` yields a mountable `.sqsh`
  directly (read with `7z`; no `unsquashfs` needed). Only the boot chain
  (xboot/uboot/secos/kernel) is encrypted.
- **The 035 package is `TIMGPKGVER40`**: 0x460-byte PIMG headers, length u32 at
  +0x04, components back-to-back to EOF, and **every payload is
  vendor-encrypted (AES-256-CBC)**. `parse_timg.py` walk-validates the VER40
  table but does not decrypt.
- **The firmware AES-256 key is the same across 026/032/035.** It is embedded in
  `libfwup.so.4.0` and read at runtime from its `PT_LOAD` mapping — **not
  reproduced in this repo** (ADR 0001/0005). The classic decryptor's key
  therefore also decrypts VER40 payloads — **confirmed on the 035 package: all 19
  components decrypt cleanly** (boot chain as uImages; `fs`/`ap`/`apext` as
  `gzip`→NFSB→SquashFS; several per-component MD5s verified). `libfwup` additionally performs the
  RSA-2048/PSS/SHA-256 whole-image verification (doc 57). An independent VER40
  unpacker: `github.com/theubusu/unixtract` (`nvt_timg_pkg`).
- **Acquisition:** the OTA stages the signed package at `/swdl/autorun.upg`
  during download; it can be copied off before the apply step. The 035 package
  is `TIMGPKGVER40`, 916,689,484 bytes, sha256
  `1541533efb2c7571194d557239ddf8ec2b20ff476c785da0244b24458ecd8b35`. The binary
  is not committed (ADR 0005).

## 6. 035 content is 032 plus four files (post-decryption diff)

Decrypting the 035 VER40 package and comparing its filesystems against the
classic 032 package (both reduced to SquashFS) shows 035 is a **micro-update
over 032**:

| Partition | 032 → 035 |
|-----------|-----------|
| fs (rootfs) | **byte-identical** — 2290 files, 0 changed/added/removed (same SELinux policy, same libs) |
| apext (Vewd engines) | **byte-identical** — 27933 files, 0 changed (Vewd 4.24.3/4.25.0, Chromium 122/124 unchanged) |
| ap (board) | **only 4 files changed**, 0 added/removed |

The four `ap` changes are small: `modules/ndp_pq.ko` (+8 B, picture-quality
kernel module), `lib/nettv/libnettvp.so` (+8 B), and two Ambilight UI animations
(`mframework/webui/PHI/page/pages/ambilight/{aurora,sunRise}.js`). The **kernel
is also unchanged** (same `6.1.124-…-ab6` build across 026/032/035).

So the substantive change was 026→032 (§4); **035 ≈ 032 + an Ambilight/PQ/NetTV
tweak**. Note the package *format* changed (032 classic with unencrypted
payloads → 035 `TIMGPKGVER40` with AES-encrypted payloads) while the decrypted
content stayed nearly identical — i.e. the OTA packaging moved to encrypted
VER40 independently of the firmware content.

## 7. libmali unchanged

`libmali.so` is **Mali Bifrost `r47p0` (build `01eac0`) on 026, 032 and 035** —
no GPU-driver version change. The 035 build is +262 KB and exports +122 symbols,
all libstdc++ / LLVM-Bifrost-compiler internals (a symbol-visibility/rebuild
change), not new GPU capability.

## 8. Method

- Parse/extract: `tools/firmware/parse_timg.py` handles both classic and VER40
  containers (walk-validation on VER40). Classic fs partitions extract straight
  to SquashFS; VER40 payloads need the `libfwup` AES key (or `unixtract`).
- Diff: extract ap0/fs0/apext0 from two builds; compare file manifests
  (path+size) and specific binaries/configs.
- Persistence: place an executable at `/swdl/telnet/telnetd`; the stock
  `run_custom_impl.sh` runs it as root in `initrc_t` at early boot.

## 9. Independent storage and maintenance observations (058.010.032.001)

The Prometheus project independently inspected the same `/swdl` and `/mtd_rwarea`
seams on `55PUS9050/12` (`TPN258E`, `058.010.032.001`). Its notes are
consistent with this document and add failure-mode details:

- Stock `run.sh` runs `restorecon -RF /mtd_rwarea` and a recursive `chmod 777`
  on `/mtd_rwarea`, so a directory created there (for example, a version store)
  does not stay private across a cold boot. `/swdl` has a different treatment:
  its root is `0755`, owned `114:114`, and labelled `unlabeled_t`; the live
  policy lets `appmgr_t` write and remove names there.
- A classic-format package carries a `sw_dl` `FORMAT-EXT4` component, so a
  classic/USB flash can reformat `/swdl`; the reported live OTA from 026 to 035
  did not. Keep an independent copy of any payload outside `/swdl`.
- The maintenance path used key-only Dropbear in RAM (static ARMHF build with
  password/PAM authentication compiled out, `-s -g -j -k -G root`), a single
  allowed maintenance source in the firewall, a pinned host key, and no Telnet.
  The host key changes at each restart unless stored separately; the `/swdl`
  and `/mtd_rwarea` trust-path limits above apply to persistent Dropbear keys.

These are external observations on `058.010.032.001`, not a qualification of
those paths on the lab unit.

## References

- doc 57 (firmware integrity chain), doc 58 (custom-firmware feasibility),
  doc 60 (NAM generic shortcut), doc 61 (native video HDR/rect-clip).
- ADR 0003 (persistence via `customer_env` — superseded on 032+ by the `/swdl`
  hook), ADR 0005 (document firmware acquisition, not binaries).
