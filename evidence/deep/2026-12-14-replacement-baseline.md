# 2026-12-14 replacement mainboard: baseline checks

Status: **VERIFIED on hardware** for the read-only inventory, Dropbear SSH,
kernel carrier, `ndp_led` backlight, runtime NFSB raw mount, and NAM `generic`
shortcut launch. **VERIFIED (partial runtime)** for browser VP9 WebM playback;
**OPEN** for native `HDR0`, `rect-clip`, and decoder ownership.

Target: Philips `55PUS8000/12`, chassis `TPA256E` / `TPN256E`, Novatek NT72690,
firmware `TPN256E_V056.002.236.191`, kernel `6.1.124-gd063554eebf5-ab6`.

The replacement mainboard was set up on the stock firmware and rooted with the
USB autoroot stick, then with the persistent `customer_env.sh` hook. The boot
chain stayed stock. The original board remains in the XBoot loop.

## Read-only inventory

`tools/deep_probe.py --hash-large-partitions` ran read-only over SSH. The raw
report stays under the gitignored `dist/` tree. Key results:

| Item | Result |
| :--- | :--- |
| Root | `uid=0(root)`, `context=system_u:system_r:initrc_t` |
| SELinux | `Enforcing` (`1`), policy version 33, policy sha256 `1459fe3888a719df5b97d5d67f2e5178d571e3e38de4fec7c3de664655ef0521` |
| Kernel | `6.1.124-gd063554eebf5-ab6`; `root=/dev/mmcblk0p19 ro` |
| Module loading | `modules_disabled=0`; unsigned vendor modules load |
| Kallsyms / dmesg | `kptr_restrict=0`; `dmesg_restrict=0` |
| Boot areas | `mmcblk0boot0`/`boot1`: 4 MiB, `force_ro=1`, `ro=1`, hash `eee415012095a8c51be032d1e713ac120211408aeebe029b8791526bbe4d30bd` |
| Vendor hook | `run.sh:461` sources `/mtd_apdat/customer_env.sh`; `run_custom_impl.sh:133` runs `/swdl/telnet/telnetd` |
| `ndp_logo.ko` | sha256 `a4ca05ce8cdb5163c0004a7ce780d8f482c866edba4745b4d5d20eae869c8985` |
| Stock listeners | `:7788` CDP and the vendor services; no `:2222` before SSH install |

## Dropbear SSH

`dist/armhf/dropbearmulti` (`0f1fa428…c7699c`, aarch64 static-pie) was installed
under `/mtd_rwarea/apdat/opt` with an on-device ed25519 host key and the
workstation public key in `root_home/.ssh/authorized_keys`. The
`root_boot.sh` backup is `root_boot.sh.bak-before-ssh-20261214`.

After a USB-less cold boot, key-only SSH on `:2222` returned `uid=0(root)` with
`context=system_u:system_r:initrc_t`; the fresh `root_boot.log` showed Dropbear
and `telnetd` started and `root_boot.ready` written.

Two observations on this board:

- A manual `root_boot.sh` re-run while the old telnetd ran failed with
  `/bin/cp: cannot create regular file '/tmp/persist/busybox': Text file busy`.
  `payloads/persist_root.sh` now replaces the runtime BusyBox through a
  temporary file and `mv -f`; the host test checks it.
- The `root_boot.opt-block.sh` bind mount of
  `/mtd_rwarea/apdat/opt/etc/profile.d` over `/etc/profile.d` returns
  `Permission denied` under the stock enforcing policy. SSH still resolves the
  prefixed `opt/bin` tools, and `opt-bin.sh` exists in the written `opt`
  directory. A permissive policy is needed for the login-shell drop-in.

## Kernel carrier

The built carrier `dist/carrier/ndp_logo_carrier.ko` (`76f09b62…c6acd31`) was
loaded into `/tmp` on the replacement board (`insmod` return 0) and exposed
`/sys/module/ndp_logo/parameters/carrier` with mode `0644`.

| Check | Result |
| :--- | :--- |
| Probe | `carrier ok: 0x0d15ea5e0d15ea5e` |
| Selftest | `buf=0xffffffc0023fc078`, marker read `0xcafebabedeadbeef` |
| `selinux_state` safe-read | `0x0101000101010100` |
| `nfsb_verify` safe-read | `0xd10343fff800865e` |
| Resolved symbols | `selinux_state`, `nfsb_verify`, `nvt_dm_check_nfsb`, `aarch64_insn_patch_text_nosync`, `copy_from_kernel_nofault`, both `KER_LED_PWM_HWFR_*` functions |

Rollback: `rmmod ndp_logo` returned 0, `/sys/module/ndp_logo` disappeared, and
a cold boot left no carrier loaded.

## Backlight

Through the loaded carrier, channel 0 returned duty `20000` / offset `105`
(`0x0000006900004e20`). `Set_Duty(0, 10000, 105)` returned 0 and the readback
was `0x0000006900002710`; `Set_Duty(0, 20000, 105)` restored the original value.

## Runtime NFSB raw mount

`payloads/nfsb_raw_mount.sh /dev/mmcblk0p19 /tmp/stock-rootfs` copied the active
rootfs from offset 4096 to `/tmp`, attached `/dev/loop0` read-only, mounted the
SquashFS read-only, and read `/etc/init.d/S21idtv.sh`. The loop device and
temporary copy were removed. No partition was written.

## NAM `generic` shortcut

`tools/nam_shortcut.c` was built for armhf with `zig cc -target
arm-linux-gnueabihf` (no `arm-linux-gnueabihf-gcc` was installed on the
workstation) and run under SELinux `Enforcing`.

| Step | Result |
| :--- | :--- |
| Probe | `NAM version: v1.2.22 [20241029]`; `generic pid=981 state=1` |
| Launch local URL | `launch_rc=0`; state became `3` with the same PID `981` |
| Local HTTP server | received `GET /` from the TV |
| Second launch while state `3` | `generic shortcut is not ready (state 3)`; the close operation did not return state to `1`/`2` in 3 s |

The probe binary prints NPC client-monitor diagnostics to stderr; its exit codes
and state reads are clean. The first launch from state `1` works on this build.

## Native video smoke test

The TV has no `gst-launch-1.0` or `gst-inspect-1.0` binary; it has the
GStreamer plugins and `/mtd_apexe/board/gstomx.conf`. A local 3-second 640×360
VP9 WebM was played in a page with `<video autoplay muted loop>`. The resident
browser reported:

```text
canPlayType(vp09.00.10.08) = probably
videoWidth=640 videoHeight=360 readyState=4 error=null
currentTime advanced through 2.2 s and looped to 2.97 s
```

The browser process was driven through CDP; the local server logged the page
and `vp9.webm` requests. This is browser VP9 playback only. The follow-up native pipeline run, including
the `HDR0` metadata path and `rect-clip`, is in
[2026-12-14 native video runtime](2026-12-14-native-video-runtime.md); Opus/AAC
and decoder-ownership checks remain open.

## Limits

- These checks are on the replacement mainboard. The original-board rows in
  `STATE.md` remain historical.
- No boot area, p9, boot partition, or NFSB image was written.
- Browser playback alone does not prove the OMX path; the separate native
  runtime evidence covers that pipeline.
