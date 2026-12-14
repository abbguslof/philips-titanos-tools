# 62 — Live raw eMMC dump (V056.010.035.001): at-rest encryption confirmed, newly-readable partitions, and the device keystore is wrapped

Date: 2026-12-14
Status: **REPORTED** (external hardware, `50PUS7810/12` on `V056.010.035.001`;
read-only live partition dump; not maintainer-reproduced).
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS,
kernel `6.1.124-gd063554eebf5-ab6`, now running **V056.010.035.001**
(2026-11-27). All findings are from the author's own unit under authorized
research. No device identifiers, firmware binaries, or keys are reproduced here
(ADR 0001/0004/0005/0007).

## 1. Verdict

Doc 57 inferred boot-stage at-rest encryption from the **OTA package** copies and
could not inspect the live partitions. This note **dumps the live eMMC directly**
(26 read-only partition reads, every image verified on-TV `sha256` == local) and
settles the open points:

1. **Boot-stage code bodies are genuinely AES-encrypted at rest — confirmed, not
   inferred.** The U-Boot uImage *headers* are plaintext (so `file(1)` reads build
   names, dates, load/entry addresses, CRCs), but the *payloads* of `secos`,
   `kernel` and `fdt` are encrypted: the kernel payload measures Shannon entropy
   **8.000**, and the `secos` payload is **byte-identical to the encrypted bytes
   doc 57 recorded from the OTA** (`a6 0d 95 b3 ee 17 45 31 …`). The device-tree
   payload does **not** carry the `d00dfeed` FDT magic — also encrypted.
2. **Several partitions doc 57 never examined are plaintext and fully readable
   from a bare dump:** the `aq`, `pq` and `frc_fw` tuning filesystems (ext4/ext2),
   the `ddrcfg` DDR-training script, and the `bootlogo` JPEGs.
3. **The device keystore (`devcfg`) is a readable ext4 filesystem, but every key
   in it is wrapped/encrypted at rest.** There are *no* cleartext private keys.
   Dumping the partition does **not** yield usable keys — unwrapping needs the
   OTP-rooted key held in the secure OS, the same root of trust that protects the
   boot chain (doc 57 §2, doc 58).

## 2. Method

Live TV on 035, read-only `cat /dev/mmcblk0pN` over the author's dropbear SSH
(doc 54), streamed to the workstation; **no writes to flash**. 26 partitions, the
firmware/boot/config set (the ones no prior raw copy existed for). Integrity:
for every image, on-TV `sha256sum /dev/mmcblk0pN` was compared to the local file
— **26/26 match**, so the streamed bytes are intact (the staged `dd`→copy route
was held as a fallback for any mismatch; none occurred).

Offline triage used `file(1)`, a Shannon-entropy/printable-ratio pass, `debugfs
-R` (read-only, no mount, no root) for the ext filesystems, and format-only
classification of the keystore (first bytes + entropy + PEM/DER/text markers) —
**no secret bytes were read or recorded**.

## 3. Boot stages: headers plaintext, bodies encrypted (confirms doc 57)

| Partition (slot A) | `file(1)` on the header | Payload at rest |
| :--- | :--- | :--- |
| `secos0` (p13) | uImage `secos-a6de2e4-NT72690_TPV`, Standalone, 3,931,432 B, 2025-04-07 | **encrypted** (payload == OTA's encrypted bytes) |
| `ker0` (p17) | uImage Linux ARM64, OS Kernel, Not compressed, 20,504,584 B, 2025-05-27 | **encrypted** (payload entropy 8.000; no ARM64 `Image` magic, no `Linux version` banner) |
| `fdt0` (p15) | uImage FDT Linux/ARM 64-bit, 82,093 B, 2026-01-05 | **encrypted** (no `d00dfeed`) |
| `kerupm` (p21) | uImage Linux ARM64, OS Kernel, 19,841,032 B, 2024-11-08 | encrypted (recovery/update kernel) |
| `boot0`/`boot1` (p1/p2) | `data`, 24 MiB, ~98 % zero-padded | encrypted small payload |
| `ddrfw` (p5/6) | `data` | **all-zero on this unit** (unused) |

So the only *new* readable content from the boot stages is the **uImage header
metadata** (component build IDs and timestamps). The code itself remains gated on
the on-die key; doc 57 §2/§3 and doc 58's "no self-signed boot image" conclusion
stand unchanged.

## 4. Newly-readable partitions (not covered by doc 57)

Read with `debugfs -R` — no mount, no root.

| Partition | FS | Contents (non-sensitive firmware) |
| :--- | :--- | :--- |
| `aq` (p22) | ext4 | `Philips_EU_AMP.bin` (~22 MB), `Philips_EU_AQ.bin`, `AudioDSP_DapData.bin` — audio amp / EQ / Dolby DAP tuning |
| `pq` (p23) | ext4 | `ap_pq.bin` (~14 MB), `dolby.bin` — picture-quality + Dolby tables |
| `frc_fw` (p30) | ext2 | `tpv_{55,65,75}MLED810_ldc_isp.bin`, `tpv_nt353_isp.bin` — local-dimming / ISP firmware per panel |
| `ddrcfg` (p3/4) | raw | **plaintext DDR-training script**, id `DDRCNT690_TPV_16DDR4_2133_16G_32DDR3_2133_4G4G_…`, U-Boot-style (`wmem`, `uartInit`, `dw`) |
| `bootlogo` (p24) | `PACKLOGO` container | two boot-splash **JPEGs, 1920×1080** (`bootlogo_php.jpg`, `bootlogo_aoc.jpg`) |
| `tcon0/1` (p25/26) | raw | binary panel-register tables (not text) |
| `panel_info` (p27), `log` (p36) | raw | all-zero / empty on this unit |

The `aq`/`pq`/`frc_fw` blobs are vendor tuning assets common to the build (not
device-unique); they are the plausible targets if anyone wants to study Philips
audio/picture processing on this chassis.

## 5. The device keystore (`devcfg`, p10) — readable filesystem, wrapped keys

`devcfg` is an ext4 filesystem holding the unit's content-protection credentials
and identifiers. **Filenames and sizes are readable; every key payload is
encrypted at rest.** The keystore is documented here as *schema only* — no device
identifier values, key bytes, or digests are reproduced (ADR 0004/0007).

Provisioned material, by category:

- **DRM device keys / keyboxes** (per system): Widevine, PlayReady group certs,
  Apple FairPlay provisioning, plus files named for a device *private* key.
- **Symmetric / wrapped-key blobs**: an AES platform key, and several `*.enc`
  wrapped blobs.
- **Device identifiers** (redacted): MAC, serials, Netflix ID, ESN.

### 5.1 Are any of these usable private keys? No.

Format-only classification (first bytes + entropy + marker scan) of the
key-bearing files:

- **Zero cleartext keys.** No PEM (`-----BEGIN`), no `PRIVATE KEY` string, no DER
  `SEQUENCE` (`0x30`) start in any file.
- **Most are wrapped in a Novatek secure container**: they begin with the ASCII
  magic `NV` (`0x4E56`) and have payload entropy **≈ 7.8–8.0** (encrypted).
- The named AES platform key is a **symmetric** secret (by definition not an
  asymmetric private key), is not cleartext, and at 128 B is larger than a raw
  16/32-byte AES key — i.e. itself padded/wrapped.

**Consequence:** logically the keystore *contains* private-key material (DRM
device keys), but nothing is stored as a usable cleartext key. Reading the
partition off eMMC is **not** a key compromise — using any entry requires the
device-unique unwrap key, which is applied only at runtime inside the secure OS
(`secos` / OP-TEE). This is the expected, correct secure-provisioning design, and
it is consistent with doc 57's finding that the root of trust is OTP-fused and
not reachable from software. The partition remains **device-unique and
non-publishable**; it is retained locally only.

## 6. A/B slot observation

After the 035 flash, the banked A/B partitions are **byte-identical across both
banks** (`sha256` equal) for `secos`, `kernel`, `fdt`, `fs`, `ddrcfg`, `ddrfw`,
`lvdsdat` and `tcon` — the update wrote both slots identically, with no
split-recovery state. The **one exception is the 24 MiB `boot0`/`boot1` pair
(p1 ≠ p2)**: the GPT-area xboot+uboot+stbc genuinely differ between slots. That
pair is the place to look to understand the slot/recovery hand-off (open).

## 7. What this adds, and what it corrects

- **Confirms** (was inferred): boot-stage payload encryption at rest — now
  measured on the live device, not just the OTA package.
- **Adds**: uImage header build metadata; the plaintext `ddrcfg` training script;
  boot-logo JPEGs; the `aq`/`pq`/`frc_fw` tuning filesystems; the `devcfg`
  keystore schema and the "keys are wrapped, not cleartext" security finding.
- **Does not change**: doc 57 (integrity model) or doc 58 (no self-signed boot
  image; custom userspace yes, custom kernel image no). The NFSB per-block-vs-
  setup-only question (doc 57 §6.4) is still open and still needs the intrusive
  live-eMMC test, not a passive read.

Evidence: [`live-raw-partition-manifest.txt`](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/tpn256e-50pus7810-v010026/live-raw-partition-manifest.txt)
— redacted inventory (sizes, entropy, type verdict; firmware-partition hashes;
device-unique partitions marked redacted).
