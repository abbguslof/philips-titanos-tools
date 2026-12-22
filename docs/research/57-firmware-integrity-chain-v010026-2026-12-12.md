# 57 — Firmware integrity in the boot chain, V056.010.026.001

Date: 2026-12-12
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC,
Titan OS, kernel `6.1.124-gd063554eebf5-ab6`.

## 1. Verdict

Firmware integrity on this TV is **predominantly a userspace/boot-ROM concern,
with one Novatek-proprietary kernel-level extension (NFSB) that appears to be
set up but whose signature step is not observable from a running system**.
The strongest checks in the chain are, in order: (a) the SoC BootROM /
`xboot` / `secos` stack, which is encrypted at rest and almost certainly
RSA-verified against an OTP-fused root of trust (we cannot see inside — the
partitions are pure-entropy ciphertext, see §2.1); (b) the userspace
`libfwup.so.4.0` library, which does RSA-2048/PSS/SHA-256 over every
whole-image `TIMGPKGVER40` package before letting it flash (§3). **None of
the usual mainline Linux integrity mechanisms are in play**: no `dm-verity`
target is active in the live `dm` table, no `fsverity`/`ima`/`evm` symbols
exist in the kernel at all, no module signatures are enforced, no `root=`
`verity` parameter is on the kernel cmdline, and `.builtin_trusted_keys`
is empty (§4, §5, §6). What **is** compiled in the kernel is `dm-verity`
and a Novatek-proprietary **NFSB** (Novatek FileSystem Block) scheme that
wraps each RO partition with a 4 KiB header containing an sha256 root
digest + salt + an RSA-sized signature blob (§6, §2.2). Every RO partition
on the live system (`/`, `/mtd_apexe`, `/apexe_ext`) is served through a
two-layer dm chain built from NFSB-headered raw partitions, which is the
runtime evidence that NFSB is at least structurally in place. **Whether
that signature blob is actually verified (rather than merely parsed) at
each boot is not decidable from a running set**; the earliest dmesg lines
are lost and there is no public source for `nvt_dm_setup_nfsb`. The one
layer we can see every byte of — the userspace updater — is sound (§7),
and because the TV accepts factory-signed older builds it inherits any CVE
in the longest-standing signed firmware TPV has ever released for this
chassis (§8).

## 2. BootROM / SPL / preloader

### 2.1 What's visible

`/proc/cpuinfo`/`uname` report `aarch64` on NT72690 (ARM Cortex-A53×4
+ Mali G52 per the published 50PUS7810/12 spec). Novatek NT72690 is a
**secure-boot-class SoC** — the exact silicon features (OTP banks,
ROM-based public-key verification, encrypted boot) are not published in a
free datasheet we could find. What we **can** demonstrate from the
delivered OTA (`Autorun.upg` for V056.010.026.001, SHA-256 and layout
described in `firmware/extracted_010026/MANIFEST.md`):

- Partition 00 `vertbl` → `boot0` (548 bytes) is a **secure-boot version/
  hash table** — pure-entropy data (see
  `firmware/extracted_010026/00_vertbl.dec`, no readable strings).
- Partitions 01 `xboot`, 05 `uboot`, 06 `secos`, 08 `kernel` are shipped as
  `u-boot legacy uImage` wrappers whose **payload bodies have Shannon
  entropy ≈ 8.000 bits/byte** and no recoverable magic
  (`06_secos.dec` tail-after-uImage-header: `a6 0d 95 b3 ee 17 45 31 …`;
  `08_kernel.dec` tail: `23 12 1f 55 …` — no `MZ`, no `ARM\x64` at
  offset 56, no `Linux version` string anywhere). Script used:
  `research/firmware-integrity-2026-12-12/entropy-probe.py`-style one-liner
  in `evidence/.../fw-integrity-runtime-D.txt`.
- The corresponding version string in the shipped `18_version_info.dec` is
  `model:TPN256E_V056,rev:001,ChipID:690,SWType:secure,upgrade_xboot:yes,
  PKG_KWORD:PH_2K25_ALL_EU_NT72690`. `SWType:secure` + `upgrade_xboot:yes`
  means TPV's own release manifest declares this as a secure-boot build
  whose bootloader is itself upgradable **through** the secure chain.

### 2.2 What it implies

Four of the five lowest layers (`xboot`, `uboot`, `secos`, `kernel`) are
encrypted at rest — not merely compressed. Decrypting them would require
the SoC's OTP-fused key, which never leaves the die. The owner's prior
work (`firmware/ex/root/board/UPDATE_MECHANISM_ANALYSIS.md`, §11)
records a live downgrade-flash accepted on this exact chassis, which
tells us the SoC accepts any TPV-signed image (no monotonic
secure-version counter), but does not tell us whether unsigned or
tampered images would be rejected. Given the shipped `.upg`'s layering is
built around an RSA-2048/PSS signature (§3) and the SoC path is encrypted
+ structured, the honest reading is: **BootROM + xboot almost certainly
verify a signature rooted in OTP fuses**, but we cannot cite a
specific check from inside the running TV.

**Verdict for this layer**: present and plausibly strong, not
independently verifiable from the extracted artifacts alone.

## 3. U-Boot / bootloader

### 3.1 Partitions and layout

The flash layout on the live TV (`/dev/nvt-part-name/*` symlinks
captured in `evidence/.../fw-integrity-runtime-B.txt`) shows the
bootloader partitions on the eMMC boot area, not on the user data area:

```
boot0       -> ../mmcblk0p1    (xboot + uboot + stbc live here)
boot1       -> ../mmcblk0p2    (A/B banked second copy)
ddrcfg0/1   -> ../mmcblk0p3/4
ddrfw0/1    -> ../mmcblk0p5/6
secos0/1    -> ../mmcblk0p13/14  (OP-TEE / secure OS)
fdt0/1      -> ../mmcblk0p15/16  (device tree)
ker0/1      -> ../mmcblk0p17/18  (Linux kernel)
fs0/1       -> ../mmcblk0p19/20  (rootfs — NFSB-wrapped squashfs)
```

### 3.2 Can we read U-Boot?

**No — the `uboot` partition body is encrypted** (`05_uboot.dec` body
entropy 8.000, zero readable strings; see §2.1 for the measurement).
From the TV side the `boot0` / `boot1` partitions are enumerable under
`/dev/nvt-part-name/`, but reading them yields the same encrypted blob.
The TV does **not** expose the `boot0` partition through any API we
have — `cat /dev/mmcblk0p1` from `root` works (permissions allow it)
but what it returns is ciphertext.

### 3.3 Is there FIT-image signature verification in U-Boot?

Not detectable statically from the shipped form. The uImage headers are
the **legacy** U-Boot format (magic `0x27051956`, 64-byte header,
`u-boot legacy uImage` per `file(1)`), **not** FIT images. Mainline
U-Boot `CONFIG_FIT_SIGNATURE` works on FIT images only. So whatever
signature-based hand-off happens between xboot → uboot → kernel on
this platform is **Novatek-proprietary and happens inside the encrypted
pre-boot stack**. The `vertbl` 548-byte binary (§2.1) is consistent with
being the serialized "signed table of allowed image hashes per slot"
that such a chain would consume.

**Verdict for this layer**: encrypted, inaccessible, structurally
present. No FIT-signature or verified-boot cmdline parameter.

## 4. Kernel command line / `init`

Captured 2026-12-12 (`evidence/.../fw-integrity-runtime-A.txt`; also
`research/firmware-integrity-2026-12-12/cmdline.txt` from the clean-boot
snapshot):

```
console=ttynull,115200 rootfstype=squashfs quiet maxcpus=4 rootwait
no_console_suspend earlycon=uart8250,mmio32,0xfd099000,baudrate=115200
nvt_pstore_mmc.blkdev=/dev/mmcblk0p36 page_pinner=on page_owner=on
root=/dev/mmcblk0p19 ro
```

No `dm-verity`, `verity=`, `rootflags=verity`, `dm-mod.create=`,
`fsverity`, `ima_*`, `evm=`, `audit=`, `lockdown=`, or `init=` override.
Default `init` is BusyBox's `/sbin/init` driving `/etc/inittab` (`cat
09_fs_root/etc/inittab`): the first `::sysinit:` line runs
`/etc/init.d/rcS`, which runs the `S??*` scripts in `/etc/init.d/` in
order. `S21idtv.sh` (§6) is the one that mounts the big RO partitions.

The root device `root=/dev/mmcblk0p19` is the raw `fs0` block device,
but live `/dev/root` is a symlink to `/dev/dm-1`
(`evidence/.../fw-integrity-runtime-F.txt`). So root reaches the kernel
through a 2-level dm stack even though the cmdline names a raw partition —
that re-mapping is done kernel-internally by Novatek code (§6).

**`/proc/kallsyms` grep** (same evidence file, and
`research/firmware-integrity-2026-12-12/kallsyms-integrity.txt`):

```
verity_ctr, verity_dtr, verity_map, verity_hash, verity_handle_err,
dm_verity_get_mode, dm_verity_get_root_digest, dm_verity_init,
integrity_iint_find, integrity_inode_get, integrity_audit_msg,
integrity_load_keys         ← total 24+13 symbols
fsverity_                   ← 0
ima_                        ← 0
evm_                        ← 0
module_sig_check            ← 0
```

`dm-verity` **code** is compiled into the kernel (not a module). IMA,
EVM, fs-verity, kernel module signature verification are **not
compiled in at all** — the symbols are entirely absent, not merely
disabled. There is no `/sys/kernel/security/` entry whatsoever
(`ls /sys/kernel/security/` is empty per
`research/firmware-integrity-2026-12-12/security-dir.txt`), confirming
`securityfs` is either not mounted or holds nothing, which means no
IMA/EVM policy file, no kernel-managed firmware signing keyring.

**Verdict for this layer**: no mainline Linux integrity enforcement is
compiled in beyond unmounted `dm-verity` code. The only compiled-in
integrity hooks that could be reached are the Novatek NFSB targets of
§6.

## 5. IMA / EVM / audit

- `/sys/kernel/security/` is empty (above).
- `auditd` runs (started by `/etc/init.d/S02auditd`, see
  `09_fs_root/etc/init.d/S02auditd`) — generic Linux audit daemon, not
  IMA.
- No `/etc/ima/`, no `/etc/integrity/` under either `09_fs_root` or any
  overlay; a manual `find` of `09_fs_root` + `10_ap_root` +
  `11_apext_root` shows zero `ima` policy files
  (`research/firmware-integrity-2026-12-12/find-integrity-dirs.txt` —
  derived from the search in `fw-integrity-runtime-D.txt`).
- `/proc/keys` (`research/firmware-integrity-2026-12-12/keys.txt`):

```
.builtin_trusted_keys: empty         ← no built-in kernel trust keys
.builtin_regdb_keys: 2               ← wireless regdb only
asymmetri wens: 61c038651aabdcf94b…: X509.rsa
asymmetri sforshee: 00b28ddf47aef9cea7: X509.rsa
```

The two X.509 RSA keys present (`wens`, `sforshee`) are the upstream
Linux wireless regulatory database signing keys. **No firmware,
module, kernel-image, or dm-verity-table signing key is in the
in-kernel keyring.**

- `/proc/sys/kernel/modules_disabled = 0` was the prior finding (task
  prompt) and no change observed: unsigned modules load cleanly, as the
  owner's own `.ko`-loading experiments have already demonstrated.

**Verdict**: IMA/EVM are not just disabled at runtime — they are not
compiled in. Audit is present but is a logging subsystem, not an
integrity enforcer.

## 6. Novatek-specific protections — NFSB

This is the only kernel-level integrity scheme on the box.

### 6.1 Kernel exports

Grepping `/proc/kallsyms` for `nfsb_`, `nvt_dm_`, and
`nvt_crypto_rsa_pk_verify` (`evidence/.../fw-integrity-runtime-D.txt`):

```
ffffffc00801aa40 T nvt_dm_setup_nfsb
ffffffc00801b04c t nfsb_create_dev
ffffffc00801b154 T nvt_dm_setup_linear
ffffffc00801b6a0 T nvt_dm_check_nfsb
ffffffc00801b7f0 T nfsb_hash_type
ffffffc00801b7fc T nfsb_fs_offset
ffffffc00801b810 T nfsb_fs_size
ffffffc00801b824 T nfsb_hash_size
ffffffc00801b838 T nfsb_data_blockcount
ffffffc00801b848 T nfsb_data_blocksize
ffffffc00801b858 T nfsb_hash_algo
ffffffc00801b864 T nfsb_hash_blocksize
ffffffc00801b874 T nfsb_verity_salt
ffffffc00801b880 T nfsb_verity_hash
ffffffc00801b88c T nfsb_verify
ffffffc00801bb2c T nfsb_read
ffffffc00852eb98 T nvt_crypto_rsa_pk_verify
```

The names imply a dm-verity-style design: `nvt_dm_setup_nfsb` registers
a dm target; `nfsb_create_dev` instantiates it against a backing block
device; `nvt_dm_check_nfsb` validates header magic + size bind;
`nfsb_verify` checks a block hash against `verity_hash` — the fields
echo the names dm-verity publishes (`verity_hash`, `verity_salt`,
`hash_algo`, `data_blocksize`, `hash_blocksize`). `nvt_crypto_rsa_pk_verify`
is the kernel's own RSA-public-key verify entry point (uncommon;
mainline exposes `public_key_verify_signature` instead, and that is
also present — see §7's kallsyms notes).

### 6.2 NFSB header shape (direct inspection)

The decrypted `fs0` partition carries an NFSB header as its first
4 KiB. Dump (`xxd -l 64 09_fs.gunzip`, saved as
`research/firmware-integrity-2026-12-12/nfsb-header-fs.bin` and
`.hex`):

```
00000000: 4e46 5342 0301 0000 0008 0000 94c0 3801  NFSB..........8.
00000010: 0000 0000 1298 0000 1000 7368 6132 3536  ..........sha256
00000020: 0000 0000 0000 0000 0000 0000 1000 3433  ..............43
00000030: 3461 6631 3365 3430 3339 3061 3937 3437  4af13e40390a9747
```

Decoded:

- `+0x00` magic `NFSB`.
- `+0x04` version `0x0103` (u32 `0x00000103`).
- `+0x08` fs size `0x013880C0` (20,480,192 B, matches the squashfs
  payload size).
- `+0x10` hash offset / header size `0x9812` (not fully decoded).
- `+0x1B` hash algo string `sha256` (null-terminated).
- `+0x2E` hash size `0x1000` (4096 B = 1 block of hash data).
- `+0x30` → ASCII-hex sha256 **root digest**
  `434af13e40390a97478a0d56bc97559236bdcb2b971d1321e2cf37a8e2328609`
  (64 hex chars).
- `+0x70` → ASCII-hex sha256 **salt**
  `ff6ac019e95dfb70464c4424e073e3e5f44515a109fb163442bf139fe1e87a0d`.
- `+0xB0..+0x1B0` → 256 bytes of high-entropy data — **the size of an
  RSA-2048 signature**. This is what `nfsb_verify` + `nvt_crypto_rsa_pk_verify`
  would be checking.
- `+0x1B0..+0x1000` → zero padding.

This matches a dm-verity-with-signed-root-hash design: SHA-256 hash tree
over the data block, root hash in the header, root hash signed with
RSA-2048. The scheme is **Novatek proprietary** (not upstream dm-verity's
signed-root-hash form, which lives in the `/dev/mapper/` table, not in
the backing device's first 4 KiB).

### 6.3 How it gets wired up at runtime

`profile_emmc` (sourced by `/etc/init.d/S21idtv.sh`, shipped unmodified
at `09_fs_root/etc/init.d/profile_emmc`) contains:

```sh
func_mount_fs_secure() {
    while [ ! -h $1 ]; do sleep 0.1; done
    if [ -d "/dev/mapper" ]; then
        mount -t nfsb $1 /$2 2>&1 > /dev/null
        while [ $? != 0 ]; do
            sleep 0.1
            echo "!!! mount $2 nfsb fail !!!"
            …
        done
    else
        mount -t squashfs $1 /$2 2>&1 > /dev/null
        …
    fi
}
…
if [ -z "$AP_MOUNT_OVERLAY" ] || [ $AP_MOUNT_OVERLAY = "0" ]; then
    func_mount_fs_secure ${VA_MTD_EXE}     mtd_apexe
    func_mount_fs_secure ${VA_MTD_EXE_EXT} apexe_ext
else
    setenforce permissive
    func_mount_overlayfs ap     ${VA_MTD_EXE}     ${VA_MTD_RW} mtd_apexe
    func_mount_overlayfs ap_ext ${VA_MTD_EXE_EXT} ${VA_MTD_RW} apexe_ext
fi
```

Observations:

- The script passes `mount -t nfsb` to the kernel. `nfsb` is **not** in
  `/proc/filesystems` (`evidence/.../fw-integrity-runtime-F.txt`
  confirms: `grep nfsb /proc/filesystems` → empty). So either Novatek
  patched `mount(8)`/BusyBox to translate `-t nfsb` into a dm-setup
  ioctl + a subsequent `-t squashfs` mount, or the kernel exposes
  `nfsb` as a filesystem type that handles the same expansion
  internally — `strings /bin/mount`/`strings /bin/busybox` in this
  firmware is not conclusive. Either way, the net effect is what we
  see in `/proc/mounts`:

  ```
  /dev/mapper/mtd_apexe /mtd_apexe squashfs ro,seclabel,relatime,errors=continue 0 0
  /dev/mapper/apexe_ext /apexe_ext squashfs ro,seclabel,relatime,errors=continue 0 0
  ```

  i.e. the final mount type is `squashfs`, and its backing device is a
  `/dev/mapper/*` dm node — one target per RO partition.

- `/dev/root → dm-1` (not the raw mmcblk0p19) and the dm chain is two
  deep:

  ```
  dm-0: slaves=mmcblk0p19 size=61432  (raw-partition-derived)
  dm-1: slaves=dm-0        size=38080  (squashfs-facing)
  dm-2: slaves=mmcblk0p32 size=1126392
  dm-3: slaves=dm-2        size=932704
  dm-6: slaves=mmcblk0p33 size=1126392
  dm-7: slaves=dm-6        size=871664
  ```

  The pattern (`raw → dmA → dmB`) is consistent with an NFSB-verifying
  layer plus a linear remap that skips the 4 KiB header for the
  squashfs mount. No `dmsetup` binary ships with the firmware to read
  the actual table lines, and `/sys/block/dm-0/dm/name` returns
  `Input/output error` (the Novatek sysfs implementation hides these
  nodes). So we cannot capture the dm table line that would name the
  target type (`verity` vs `linear` vs `nfsb`).

- The fallback branch (`[ -d /dev/mapper ]` is false) does a plain
  `mount -t squashfs` with no integrity. This path is reachable, for
  example, if dm support is not available — a hostile early-boot
  stage could clear `/dev/mapper` to force this path, but on a live
  TV the directory exists.

- `AP_MOUNT_OVERLAY` from `/sys/firmware/devicetree/base/nvt_debugger/
  ap_overlay`: when set to any non-zero value, the script
  **unconditionally switches SELinux to permissive and replaces NFSB
  with a writable overlay**. That is a device-tree debug flag. On this
  TV `/sys/firmware/devicetree/base/nvt_debugger/` does not exist
  (`evidence/.../fw-integrity-runtime-G.txt`), so the flag defaults to
  unset → secure branch is taken.

### 6.4 What's not provable from userspace

What we **can't** observe from a running system:

- Whether `nvt_dm_setup_nfsb` actually calls `nfsb_verify` on every
  block read (as dm-verity does), or whether it only validates the
  signature once at setup and then runs as a dm-linear.
- Whether `nvt_crypto_rsa_pk_verify` is invoked from `nfsb_verify`.
- Which RSA public key `nvt_crypto_rsa_pk_verify` uses — there is
  no NFSB-signing public key in `.builtin_trusted_keys`, and the
  kernel binary itself is encrypted (§2), so the key would be embedded
  inside the encrypted kernel blob.
- Whether verification failures are fatal or only logged. Early-boot
  `dmesg` is lost (`console=ttynull` + ring overwrites;
  `dmesg.txt` starts at `[2.435215]`, after `kteeclient` has already
  loaded).

A static answer would require pulling and decompiling the running
kernel from DRAM (physical access, possibly a JTAG/UART-fallback
dump) or extracting the key from `secos` (OP-TEE) memory through a
TA-bug — both out of scope here.

**Geometry update** (`fw-integrity-runtime-H.txt`, read-only, 2026-12-12).
Re-reading the root-chain sizes narrows the lean without touching flash:
`dm-0` = 61432 sectors = 30716 KiB, which is **exactly 4096 bytes (8
sectors) smaller** than the 30720 KiB raw `mmcblk0p19`. dm-0 therefore
shaves precisely the 4 KiB NFSB header and exposes the body — the shape of
a header-strip *linear* remap, not a verity data target (verity maps the
data size and references a *separate* hash device; it does not trim the
front). `dm-1` = 19040 KiB is the squashfs size; the 11676 KiB of dm-0
past it is ~75× too large to be a SHA-256 Merkle tree for 19 MB of data, so
that tail is not an in-use verity hash tree. And `/sys/block/dm-{0,1}/dm/
{name,uuid}` both return EIO — the fingerprint of a custom (non-mainline)
dm target, consistent with a bespoke `nfsb` target rather than stock
`dm-verity`. **Net lean: NFSB validates the signed root hash once at setup,
then presents a linear remap (no per-block hash on each read).** This is a
lean, not proof — only the read-only kernel-module probe or the intrusive
live-eMMC write (doc 58 §6) would settle §6.4 — but the geometry points
away from per-block verity.

### 6.5 Init scripts

Grepping the entire extracted `09_fs_root` for `verity`/`sign`/`nfsb`
turns up zero hits in `/etc/init.d`, `/etc`, `/sbin`
(`evidence/.../fw-integrity-runtime-D.txt`). `profile_emmc` is the
only place that mentions `nfsb`. There is no init-script-level
signature check (no "verify kernel before running …" step in rcS).

**Verdict for this layer**: NFSB is structurally in place for every
RO partition on disk. Whether the signature in its header is enforced
at every block fetch is **not demonstrable from the TV side**; the
design admits it, the code is linked, the hardware exists. No other
Novatek userspace or in-kernel integrity hook exists on the boot path.

## 7. Firmware updater (userspace)

### 7.1 Binary identity and process

- Path on live FS: `/mtd_apexe/board/lib/libfwup.so.4.0`.
- SHA-256 (from the running TV,
  `evidence/.../fw-integrity-runtime-F.txt`):
  `2f260407609cc5b209b6c3890ea5acd2880721df7355725c391a928d68874989`
  (byte-identical to the copy in the extracted OTA).
- ELF: 32-bit ARM EABI5, dynamically linked, not stripped. Libraries
  that link it (`readelf -d` of each): `libttui.so`, `libidtv.so`, and
  the library self-references in its own symbol table.
- At runtime the only process that currently has `libfwup.so.4.0`
  memory-mapped is `framework-daemon` (`PID 577` on this boot;
  `fw-integrity-runtime-G.txt`). `framework-daemon` is the TV's main
  JSON-RPC orchestration daemon (previously documented in
  `UPDATE_MECHANISM_ANALYSIS.md` §23); it does the actual OTA work.
  `/swdl` is where the downloaded OTA is staged.

### 7.2 Signature algorithm and verify flow

From the symbol table of `libfwup.so.4.0`
(`research/firmware-integrity-2026-12-12/libfwup-symbols.txt`):

```
000080c1 T nvtfw_check_need_update
0000c7f9 T nvtfw_check_firmware_content_all_img
00006e7d T nvtfw_verify_whole_image           ← top-level verify
0000b889 T nvtfw_sec_verify_whole_img_sign    ← RSA-PSS verify
00006d3d W nvtfw_enable_secure_boot            ← weak; may be overridden
0002f090 V pub_key                             ← weak; 4-byte pointer, lives in .bss
000080c1 T nvtfw_check_need_update
0001bf38 r base64_dec_map                      ← PEM parsing
00013c3d T mbedtls_pk_sign
00013be9 T mbedtls_pk_verify
00012ccd T mbedtls_rsa_rsassa_pss_sign
000127bd T mbedtls_rsa_rsassa_pss_verify
000125c1 T mbedtls_rsa_rsassa_pss_verify_ext
0002d4f8 d key_bin           (16 bytes)        ← AES-128 key
0002d508 d key_bin_aes256    (32 bytes)        ← AES-256 key for payload decrypt
```

Deep decompilation of `nvtfw_sec_verify_whole_img_sign`, re-derived
fresh with Ghidra 12.2 via REA on 2026-12-12 (full pseudocode in
`evidence/tpn256e-50pus7810-v010026/fw-integrity-updater-decompile.txt`;
matches the prior `UPDATE_MECHANISM_ANALYSIS.md` §4 result on the
byte-identical binary), establishes the flow:

1. Re-read the 288-byte `TIMGPKGVER40` header. Check magic
   (`TIMG` / `PKGV` / `ER40`).
2. Size bind: `filesize - 0x120 == header[0x14]`.
3. Extract the 256-byte signature from `header + 0x20`.
4. Build `pub_key` from the library's embedded PEM template.
5. `mbedtls_rsa_set_padding(…, 1, 6)` → **RSASSA-PSS with SHA-256**.
6. Stream-SHA-256 over `header(0x120) ++ payload(0x1000 chunks)`.
7. `mbedtls_pk_verify(pk, SHA256, hash, 0x20, sig, 0x100)` →
   **RSA-2048 / PSS / SHA-256**.

The top-level wrapper `nvtfw_verify_whole_image` (same reference §4)
skips the signature step entirely when `nvtfw_enable_secure_boot()`
returns 0 (C short-circuit on `&& `), falling back only to the MD5 in
the header. `nvtfw_enable_secure_boot` is a **weak symbol** in
`libfwup.so.4.0` (status `W` in the symbol table above). On this build
no other loaded `.so` overrides it, so the default libfwup
implementation applies — and that default returns non-zero (hence
`SWType:secure` in the header applies). The weak-symbol design is
nevertheless a soft spot: a drop-in `.so` could trivially disable the
check, but doing so requires flashing a modified rootfs, which itself
is gated on §3 passing.

### 7.3 Where is `pub_key`?

`pub_key` in `libfwup.so.4.0` is a **4-byte weak object in `.bss`**
(status `V`, size 4, section 23 = `.bss`). That is a 32-bit pointer,
not the key bytes. The actual RSA key material is provided by
**`libmgr_cust.so`**, which defines `pub_key` as a strong 4-byte global
(`readelf -Ws` row `2072: 0014a530 4 OBJECT GLOBAL DEFAULT 22 pub_key`
in `research/firmware-integrity-2026-12-12/libmgr_cust-symbols.txt`).
At process load time the ARM dynamic linker resolves the weak
reference in `libfwup` against the strong definition in
`libmgr_cust` (`readelf -r libfwup.so.4.0` shows
`0002d428 … R_ARM_GLOB_DAT 0002f090 pub_key` — the linker stores the
runtime pointer at GOT offset `0x2d428`).

Scanning `libmgr_cust.so` for PEM blocks recovers the actual key at
file offset `0xf17fc` (294-byte DER SPKI, RSA-2048,
sha256(der)=`0bed3a5d72ae3b24e1657c5e05bb85cbe87edf0957cab4b5e4c7eb8ab8dfad8b`,
saved to `evidence/.../fw-integrity-signing-pubkey.pem`):

```
-----BEGIN PUBLIC KEY-----
MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAj1jo1UW1tGcueCo9ldgf
Tq9aapoc/4mKp7cpBOZjwad8cTGOnDwp4J2AKsAM9Ptu3DduieR/qAOpY30D+aI2
xcUilJ1fCUlwIN3RDYbUXSXjm8qpV2e8T0OMmXBfGL82YbcxtNt2RC/whnGYmqFe
cuIyTN2D56bj5YR4TVCqe+aAyO8lW2MCj+P5QXK1nWxfFGlyjWMpKagKFSfAbp4p
nn6BIX8dN4pdVLtjoJYntEljHls73WX0rfTMxFZjL4ab6Mt/A2RPBob3Po9AElUN
eEaYBgP9BcaFmml5m7cLw1A0UQljwKDIv5EIVnotyl4agRKfs3kqMuWPMKd+e9ak
EQIDAQAB
-----END PUBLIC KEY-----
```

This is the **firmware TIMG-package signing key**, shared across the
TPN256E chassis family. SHA-256 of the 2048-bit modulus alone would
be the natural identifier if TPV ever publishes a certificate for it;
they do not.

### 7.4 What it actually validates before flashing

- **Yes, a signature**: RSA-2048/PSS/SHA-256 over the entire
  `TIMGPKGVER40` payload with the `libmgr_cust`-provided public key
  (above), gated on `nvtfw_enable_secure_boot()` (which returns the
  `SWType:secure` build's true).
- **Yes, a hash**: payload MD5 in the header is also recomputed after
  the AES-CBC payload decrypt (see §7.5). MD5 is used for integrity
  only, not authenticity — the RSA sig is what authenticates.
- **Yes, size bind**: `filesize - 0x120` must match `header[0x14]`.
- **No freshness check**: `nvtfw_verify_whole_image` does not read the
  running version or compare it against the image version — see
  `UPDATE_MECHANISM_ANALYSIS.md` §5 for the exhaustive analysis and
  the empirical downgrade-worked confirmation on this chassis.
- **Yes, a per-partition VTBL check**: `libfwup` strings include
  `Invail NVTFW_VTBL_SIGN hdr magic`, `%s invalid pp table signature !`,
  and `%s : vtbl version rollback !` — the vendor table partition has
  its own signed structure and a rollback check. The rollback check
  is observationally NOT enforced (a downgrade installed successfully
  — see UPDATE_MECHANISM §11).

### 7.5 AES-256 payload decryption

Between `nvtfw_verify_whole_image` and the per-partition flash, the
updater runs `nvtfw_pimg_dec` which decrypts each PIMG payload with a
**static AES-256-CBC key and IV baked into `libfwup`**
(`key_bin_aes256` at `.data` offset `0x2d508`, 32 bytes; IV hardcoded
in the function, 16 bytes starting `ad af a6 99 cf f1 63 cc …`;
`libfwup-symbols.txt` + `libfwup-strings.txt` for `mbedtls_aes_crypt_cbc`
entries, and `UPDATE_MECHANISM_ANALYSIS.md` §20 for the full recovery
procedure incl. the key value). Because the key is static and
device-independent, **the AES layer is confidentiality/obfuscation,
not integrity** — it adds nothing to the trust analysis.

### 7.6 Other verification functions in `libmgr_cust`

`libmgr_cust.so` also exposes an arsenal of per-key-type verification
hooks (`research/firmware-integrity-2026-12-12/libmgr_cust-strings.txt`,
excerpt):

```
APP_MGR_Fact_GetSecurityKeyCRC
APP_MGR_SWUpdate_VerifyESNKey
APP_MGR_SWUpdate_VerifyICPKey
APP_MGR_SWUpdate_VerifyWideVineKey
APP_MGR_SWUpdate_VerifyPlayReadyKey        (25 / 30)
APP_MGR_SWUpdate_VerifyNagraKey
APP_MGR_SWUpdate_VerifyAlexaKey
APP_MGR_SWUpdate_VerifyMatterKey
APP_MGR_SWUpdate_VerifyYoutubeDeviceKey
APP_MGR_SWUpdate_DPUpdateSWVerify_Cust      ← DPS/internet SW verify
APP_MGR_SWUpdate_NetUpdateSWVerify_Cust
APP_MGR_SWUpdate_MirrorUpdateSWVerify_Cust
APP_MGR_SWUpdate_VerifyVhashFactoryMode
MID_Swupdate_VerifyFile
TZSysSVC_VerifyManufSS                       ← TrustZone
TZSysSVC_VerifyWidevineKey
TZSysSVC_VerifyPlayReadyKey
TZSysSVC_VerifyQTEKeyByDigest
TZSysSVC_VerifyOneKeyByDigest
```

The `TZSysSVC_*` family fans out through the `kteeclient` driver (loaded
module, `dmesg.txt` line `[3.015818] kteeclient module revision …
secos revision: [a6de2e48]`) to the OP-TEE/secos secure OS for
per-device key operations. The `APP_MGR_SWUpdate_*Verify*` entries are
the orchestration callbacks: `DPUpdateSWVerify_Cust` for internet (DPS)
updates, `NetUpdateSWVerify_Cust` for net updates, and `MirrorUpdateSWVerify_Cust`
for mirror/USB. These wrap `nvtfw_sec_verify_whole_img_sign` plus any
customization-specific checks.

**Verdict for the updater**: cryptographically sound for authenticity
(RSA-2048/PSS/SHA-256), uses a sensible mbedTLS stack, embeds the
trust anchor inside a userspace library (not a TEE-held secret), and
leaves an observationally-skipped rollback guard. It is the clearest
integrity check on the box.

### 7.4 Which process actually loads `libfwup.so.4.0`

`libfwup.so.4.0` is a shared library, so it only matters inside whatever
process maps it. Walking the `DT_NEEDED` graph of the whole
`10_ap_root/board` tree (every ELF, reverse-dependency BFS from
`libfwup.so`) yields a single executable at the top:

```
framework-daemon                         (board/mframework/tvfw/core/)
  └─ libsocmw.so        (DT_NEEDED)       SoC middleware
       └─ libttui.so    (DT_NEEDED)
            ├─ libfwup.so   (DT_NEEDED)   ← nvtfw_* verify/flash code
            └─ libidtv.so   (DT_NEEDED)
                 └─ libfwup.so  (DT_NEEDED)
```

- Only `libidtv.so` and `libttui.so` carry `libfwup.so` in `DT_NEEDED`;
  `libttui.so` is reached only through `libsocmw.so`, which is reached only
  by `framework-daemon`. No other ELF in the tree needs any link in the
  chain.
- `SSUNativeApp` (the "System Software Update" UI) and `chip-tv-app` (the
  main application) reference **none** of the chain libraries by string, so
  they do not `dlopen` it either. They drive updates by talking to
  `framework-daemon` over its IPC/websocket interface (the daemon is a
  `websocketpp`-based server and doubles as the JointSpace `:1925/:1926`
  backend).
- A grep hit for "libfwup" in `libmid.so` is a **false positive**: that
  library contains `libfwupd` strings (trailing *d* — an internal
  firmware-update worker task: `libfwupd_task`, `_is_libfwupd_busy`), not
  `libfwup.so`.

So the OTA signature gate (`nvtfw_verify_whole_image` →
`nvtfw_sec_verify_whole_img_sign`, §7.2) executes **inside
`framework-daemon`**, not in a standalone updater. One related observation:
`run_custom_impl.sh:137-138` bind-mounts `framework-daemon` from
`/swdl/framework-daemon` when that path exists — i.e. the daemon binary is
itself swappable through the same `/swdl` bind-mount staging the owner uses
for the Cactarium launcher, so a `framework-daemon` rebuilt to skip the
gate would run from a writable partition (a more direct form of the
`nvtfw_enable_secure_boot` soft-spot in §7.2).

## 8. Attack-surface implications

(Factual, no exploit recipe. The owner has persistent root already; this
section is an inventory of what persistent root can do against the
integrity model.)

1. **Replace or shim userspace binaries** (anything under
   `/mtd_rwarea`, where the owner's `root_boot.sh` already installs
   dropbear and tools). This bypasses nothing of §7 because the OTA
   signature is checked **before flash**, not at runtime — a modified
   binary installed in `/mtd_rwarea` runs unchallenged. The NFSB layer
   is per-partition, and `/mtd_rwarea` is an ordinary ext4 on
   `/dev/nvt-part-name/apdat` (`mmcblk0p31`), **not** NFSB-wrapped
   (`fw-integrity-runtime-A.txt`).

2. **Modify the RO-mounted `/mtd_apexe` content at rest**. The
   partition `/dev/nvt-part-name/apexe0` (`mmcblk0p32`) is writable
   as root in principle (block device permissions are the gate). If a
   write altered content under the NFSB hash tree and the kernel's
   NFSB layer does hash-check on read (as its symbol names imply),
   the modified block would fail verification and reads would return
   I/O errors. If the kernel's NFSB only validates the signed root
   hash at setup and then runs as a plain linear mapping, a direct
   block write would stick with no runtime signal. **This is the
   unresolved question §6.4.** Live-testing this (writing a known
   byte to an unused offset in `/dev/mmcblk0p32` and then reading via
   `/dev/mapper/mtd_apexe` at the mapped offset) is a safe passive
   test the owner could run if they want closure; it does not break
   the TV (the mapped size is smaller than the raw size, so writes
   past the mapped range are harmless, and a hash mismatch would
   only cause a read error on that block).

3. **Override `nvtfw_enable_secure_boot` with a dropped-in `.so`**.
   The symbol is weak in `libfwup.so.4.0` (§7.2); an `LD_PRELOAD` or
   a replaced `libmgr_cust.so` with a strong non-zero stub would
   disable the signature check inside the updater. This changes what
   OTA packages the TV would install — not what the TV currently
   runs — but makes it trivially accept unsigned `.upg` from USB. The
   write to `/mtd_apexe/board/lib/libmgr_cust.so` must survive NFSB
   (point 2 again).

4. **Install a factory-signed older `.upg`** (no code required).
   Already demonstrated by the owner on this chassis (UPDATE_MECHANISM
   §11). This is the lowest-cost route to a known-weaker build.

5. **Modify the kernel at rest** on `/dev/nvt-part-name/ker0`
   (`mmcblk0p17`). The partition is encrypted (§2.1), and secos/
   xboot presumably decrypt + verify it. The owner cannot produce
   a validly-encrypted modified kernel without the SoC OTP-fused
   key. This path is closed to any non-vendor party.

6. **Modify the bootloader at rest** on `boot0`. Same block as (5),
   same OTP-level encryption. Closed.

7. **Attack the `.builtin_trusted_keys` keyring**. It is empty (§5);
   there is no on-box kernel trust key to spoof. All trust decisions
   that reach the kernel do so through the encrypted boot stack
   (xboot verifies secos, secos verifies kernel, kernel verifies
   nothing further in-band).

The practical shape: a researcher with persistent root and the ability
to write `/mtd_apexe` content *directly* at the block level can
redistribute userspace. A researcher without the SoC's OTP key cannot
replace the bootloader, kernel, or TEE.

## 9. Open questions

- **Does `nvt_dm_setup_nfsb` call `nfsb_verify` on each block read**,
  or only on setup? — resolved by either (a) extracting + decompiling
  the running kernel, or (b) the passive live test in §8.2.
- **Which RSA key does `nvt_crypto_rsa_pk_verify` use for NFSB**? —
  not `.builtin_trusted_keys` (empty). Likely embedded inside the
  encrypted kernel. Resolved by (a) above.
- **Does xboot verify an RSA signature over the secos/kernel/fdt
  partitions**? — strongly implied by `SWType:secure` and the
  presence of `vertbl`, but xboot is encrypted; resolved only by a
  SoC secrets dump or an NT72690 datasheet leak.
- **Does the secos boot enforce an OTP monotonic secure-version
  counter**? — UPDATE_MECHANISM §11 empirically says no (an older
  signed build installed).
- **Does the kernel's `/dev/mapper/*` dm-target type actually say
  `nfsb` or `linear`**? — `dmsetup` is absent from the firmware;
  statically pulling `dm_table_create`'s call graph would answer it.
- **Does the Novatek-patched mount translate `-t nfsb` → ioctl +
  `-t squashfs`, or is `nfsb` a real FS registered after an init
  module loads**? — observational: `grep nfsb /proc/filesystems` →
  empty, so the latter is only possible if nfsb is registered
  briefly, used, then unregistered; no evidence for that.
- **Early-boot dmesg** is lost (`console=ttynull` + ring overwrite).
  Serial-console UART at `0xfd099000` would recover it; §9 of
  `TODO.md` already flags a UART probe as a useful next step.

## 10. Reproduction footprint

### 10.1 SSH / telnet commands run against the live TV

All via `ssh tv` (OpenSSH → dropbear on `:2222`). Short-lived, one at a
time; output went to local files that became the redacted evidence set under
[`evidence/tpn256e-50pus7810-v010026/`](https://github.com/abbguslof/philips-titanos-tools/tree/main/evidence/tpn256e-50pus7810-v010026).

- Batch A (`fw-integrity-runtime-A.txt`): `cat /proc/cmdline`,
  `cat /proc/mounts`, `cat /proc/filesystems`, `uname -r`,
  `cat /sys/fs/selinux/{enforce,policyvers}`,
  `ls -la /sys/kernel/security/`.
- Batch B (`fw-integrity-runtime-B.txt`):
  `grep -E "^[0-9a-f]+ [tTwWdD] (verity_|dm_verity|fsverity_|ima_|evm_|integrity_|module_sig_check|mod_verify_sig|key_verify_signature)"
   /proc/kallsyms` and symbol-class counts; `command -v dmsetup`;
  `/sys/block/dm-*/dm/{name,uuid,suspended,use_count}`;
  `ls /dev/nvt-part-name/`; `/proc/config.gz`/`/boot/config*` probe.
- Batch C (`fw-integrity-runtime-C.txt`): `ls -la /dev/mapper/`,
  `stat` the dm nodes, `/proc/kallsyms` broad verify/sign sweep,
  `grep crypt_ctr /proc/kallsyms`, `dmesg | head`.
- Batch D (`fw-integrity-runtime-D.txt`):
  `grep -E "^[0-9a-f]+ [tTwW] (nfsb_|nvt_|NVT_|secboot|verify_blob|rsa_pss)" /proc/kallsyms`,
  `ls /etc/init.d`, head `/etc/inittab`, `ls /dev/nfsb* /dev/mapper/*`.
- Batch E (`fw-integrity-runtime-E.txt`): truncated; superseded
  by F after dropbear wedged (see §10.4).
- Batch F (`fw-integrity-runtime-F.txt`): post-recovery dm slaves,
  `/dev/root` resolution, `ls /sys/firmware/devicetree/base/nvt_debugger/`,
  mounts audit, `sha256sum /mtd_apexe/board/lib/{libfwup.so.4.0,libmgr_cust.so}`.
- Batch G (`fw-integrity-runtime-G.txt`): SELinux mode confirmation,
  nvt_debugger absence, grep process maps for `libfwup`, PS filter for
  update tasks, `/swdl` + `/mtd_tmpdat/ota/` staging dirs.

### 10.2 Pulled binaries

(Already in the extracted-OTA tree — no live pull needed, confirmed
byte-identical to the live copies by `sha256sum`.)

- `10_ap_root/board/lib/libfwup.so.4.0` from the extracted OTA tree,
  kept locally for analysis (not committed).
  SHA-256 `2f260407609cc5b209b6c3890ea5acd2880721df7355725c391a928d68874989`.
- `10_ap_root/board/lib/libmgr_cust.so` from the extracted OTA tree,
  kept locally for analysis (not committed).
  SHA-256 (live) `ec01a2083496a92b5d75b62b1bb57240def1b3eaccf54d14595230e341ea5f1a`.

### 10.3 Shell tool outputs (saved under research dir)

- `libfwup-strings.txt`, `libfwup-symbols.txt`, `libfwup-dynsym.txt`
  (produced by `strings -a`, `readelf -Ws`, `nm -D`).
- `libmgr_cust-strings.txt`, `libmgr_cust-symbols.txt` (same tools).
- `nfsb-header-fs.bin` (first 4 KiB of `09_fs.gunzip`) and `.hex`
  (hexdump).
- `kallsyms-security.txt` (collated greps from this investigation).

### 10.4 Decompilation path

REA's Ghidra provider first reported `unsupported_version: Update
JAVA_HOME to a 64-bit full JDK 25` — Ghidra had been upgraded to 12.2
(needs JDK ≥25) while REA's MCP registration still pinned
`JAVA_HOME=/usr/lib/jvm/java-21-openjdk`. This was repaired mid-session by
repointing the REA server's `JAVA_HOME` to the already-installed Zulu
JDK 26 (`/usr/lib/jvm/zulu-26-fx`) and reconnecting. **The deep
decompilation of `nvtfw_sec_verify_whole_img_sign` cited in §7.2 was then
re-derived fresh with Ghidra 12.2 via REA** (full pseudocode, plus its
caller `nvtfw_verify_whole_image` and `nvtfw_enable_secure_boot`, in
`evidence/tpn256e-50pus7810-v010026/fw-integrity-updater-decompile.txt`).
It matches the prior investigation in
`firmware/ex/root/board/UPDATE_MECHANISM_ANALYSIS.md` §4 on the
byte-identical binary (SHA-256 unchanged between V056.002.236.191 and
V056.010.026.001; see §21 of that document). New confirmation this session:
`nvtfw_enable_secure_boot` compiles to `return 1;` (signature enforcement
ON in this build), and the sole executable that loads `libfwup.so.4.0` is
`framework-daemon` via `libsocmw.so → libttui.so/libidtv.so → libfwup.so`
(§7.4).

### 10.5 Dropbear impact

I wedged `:2222` once during the investigation (stacked SSH probes hit
Dropbear's per-IP unauth limit while the earlier r8152 kernel task was
holding a stale shell). Recovered by stopping probes for ~90 s, then
reconnecting with `ConnectTimeout=45`. A single wedge, then back to
one-session-at-a-time. The coordinator meanwhile cold-booted the TV
and dropped a clean-boot snapshot into
`research/firmware-integrity-2026-12-12/` which this doc consumes
(modules.txt / keys.txt / dmesg.txt / kallsyms-integrity.txt / etc.).
