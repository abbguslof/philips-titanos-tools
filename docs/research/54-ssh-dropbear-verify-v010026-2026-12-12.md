# Dropbear SSH on install prefix: reproduces on `TPN256E_V056.010.026.001`

Status: **REPORTED (external).** The public recipe in doc 23 was verified on
`55PUS8000/12`, firmware `TPA256E_V056.002.236.191`. This note confirms it
reproduces, byte-equivalent in behaviour, on a different chassis and firmware.

Target:

| Field | Value |
| :--- | :--- |
| Model | Philips `50PUS7810/12` |
| Chassis | `TPN256E` |
| Firmware | `TPN256E_V056.010.026.001` (build `2026-07-01`) |
| Kernel | `6.1.124-gd063554eebf5-ab6 aarch64 #4 SMP PREEMPT Tue May 27 11:36:10 CST 2025` |
| Scope | Owner-authorized runtime install over an existing persist-root telnet shell (doc 06 / `payloads/persist_root.sh`). Flash is untouched. |

## Build

Followed doc 23 exactly:

- `zig 0.17.1` on `x86_64-linux` host
- Target `aarch64-linux-musl`, bundled libtom, no PAM/zlib/syslog/lastlog/utmpx/wtmp
- Dropbear source `https://github.com/mkj/dropbear` at commit `17549ea6`
- `src/default_options.h` patch:
  - `DEFAULT_PATH "/usr/bin:/bin"` →
    `"/mtd_rwarea/apdat/opt/bin:/usr/bin:/bin"`
  - `DEFAULT_ROOT_PATH "/usr/sbin:/usr/bin:/sbin:/bin"` →
    `"/mtd_rwarea/apdat/opt/bin:/usr/sbin:/usr/bin:/sbin:/bin"`
- `make MULTI=1 SCPPROGRESS=1 PROGRAMS="dropbear dbclient dropbearkey dropbearconvert scp" dropbearmulti`
- Stripped with `llvm-strip`.

Result on this host:

```
file:    ELF 64-bit LSB pie executable, ARM aarch64, static-pie linked, stripped
size:    773,848 B
sha256:  7212800a46d14a24014030e9af8efd56aa6ae6b03e321ad3314e79edf2595346
INTERP:  none
NEEDED:  none
baked:   /mtd_rwarea/apdat/opt/bin:/usr/sbin:/usr/bin:/sbin:/bin
```

Doc 23's reference (built 2026-11-10) was 729,504 B with sha256
`0f1fa428c012ea977335e504c882c9e9205f86f6c6a172c271ca2d5a98c7699c`. The
~44 KB / ~6% difference is from Zig's internal library drift over the ~1 month
since that build — the toolchain tag `0.17.1` moves within its series without a
version bump. **All contract-level properties match:** static-pie aarch64, no
interpreter, no shared-library dependencies, correct baked PATHs.

Full record: [evidence/.../dropbear-build-verify.txt](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/tpn256e-50pus7810-v010026/dropbear-build-verify.txt).

## Install

Followed doc 23 and `payloads/root_boot.opt-block.sh` unchanged. Pre-cold-boot
verification: started `dropbearmulti` manually with the options the boot
block uses, SSH from workstation succeeded first try with a dedicated key.
`:2323` telnet remained up throughout.

## Cold-boot verification

Unplugged AC 10 s, replugged, waited for bring-up, SSH from workstation on
`:2222`:

| Check | Result |
| :--- | :--- |
| `uptime` from SSH login | `up 1 min, load average: 10.22, 2.35, 0.77` (boot storm) |
| `id` | `uid=0(root) gid=0(root) groups=0(root) context=system_u:system_r:initrc_t` |
| `:2323` telnet still listening (recovery) | yes |
| `netstat -ltn` for `:2222` | `0.0.0.0:2222 LISTEN` and `:::2222 LISTEN` |
| `/root` | `tmpfs on /root type tmpfs (rw,seclabel,relatime,size=1024k,mode=700)` |
| `/root/.ssh/authorized_keys` | 600, root-owned, present |
| `dropbearmulti` process | `dropbear -F -p 2222 -r …/ed25519_host_key -s` |

The ordering constraint from doc 23 holds here too: the opt-block inserts
**between** the driver-marker wait / 5-second firewall safety delay **and**
the busybox-copy anchor line in the persist-root `root_boot.sh`. The boot
firewall has finished flushing INPUT by the time dropbear comes up, so the
`:2222 ACCEPT` rule survives.

Evidence: [evidence/.../dropbear-cold-boot.txt](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/tpn256e-50pus7810-v010026/dropbear-cold-boot.txt).

## Observations specific to V056.010.026.001

- SELinux domain at login is `initrc_t` (same as doc 23 and doc 06's persist
  shell). No new `exec_t` transition is needed; the firmware does not gate
  dropbear by label.
- `/root` is initially a mode-755 squashfs directory (`/dev/root on /`); the
  tmpfs overlay is required for dropbear to accept `/root/.ssh` as the home
  for pubkey auth. The boot block's tmpfs mount at mode=700 covers this.
- Dropbear ships no `sftp-server`; OpenSSH `scp`'s default SFTP mode breaks
  with `sh: /usr/libexec/sftp-server: not found`. Use `scp -O` legacy mode or
  stream via `ssh host 'cat > /path' < local` (what `cactariumctl`-style
  installers do).

## Rollback

Same as doc 23. `/mtd_rwarea/apdat/opt/disabled` as a kill switch, or restore
the `root_boot.sh.bak-before-ssh-<stamp>` the opt-block install leaves.

## Open

- Byte-identical reproduction across Zig 0.17.1 point builds. Expected not to
  hold; not a regression.
