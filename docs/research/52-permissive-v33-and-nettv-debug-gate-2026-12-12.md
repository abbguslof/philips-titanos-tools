# Permissive v33 policy loaded on 50PUS7810/12; NetTV debug gate file created

Status: **REPORTED** on `50PUS7810/12` (`TPN256E`, `V056.010.026.001`).
Confirms the v33 permissive-policy procedure from
[doc 15](15-selinux-runtime-control.md) reproduces on a newer `TPN256E`
firmware, lifts the SELinux block noted in
[doc 51](51-devview-protocol-and-qa-loader-2026-12-12.md) that prevented
creating `/mnt/browser/nettv/enable_debug_port`, and records a visible
Chromium CDP side effect (a new Service Worker registration) on the launcher
after the gate flips.

Target:

| Field | Value |
| :--- | :--- |
| Model | Philips `50PUS7810/12` |
| Chassis | `TPN256E` |
| Firmware | `TPN256E_V056.010.026.001` |
| Kernel | `6.1.124-gd063554eebf5-ab6 aarch64` |
| Scope | Owner-authorized; no boot-chain or flash writes; all changes contained to `/mtd_rwarea/apdat/` and SELinux runtime. |

## Big finding: the policy binary is byte-identical across firmwares

The stock on-disk policy at `/etc/selinux/targeted/policy/policy.30` on this
`V056.010.026.001` unit has sha256
`b006903773993f56000a4207b193b7784b63ca5211699cb872b9964311780ccb` — **the
same bytes doc 15 reports on the `V056.002.236.191` lab**. Philips did not
touch the SELinux policy between those two `TPN256E` firmwares (and probably
not for the whole family). The doc-15 build recipe therefore reproduces
without modification:

```sh
checkpolicy -b -C -c 33 -o policy.cil   policy.disk.bin
sed -nE 's/^\(type ([^)]*)\)$/(typepermissive \1)/p' policy.cil > permissive.cil
secilc -c 33 -o policy.33.perm.bin policy.cil permissive.cil
```

Output structure matches doc 15 exactly:

| Metric | Value | Matches doc 15? |
| :--- | :--- | :--- |
| Size | 252,211 bytes | yes |
| Types | 1120 | yes |
| typepermissive entries | 1120 | yes |
| Policy version | 33 | yes |

The exact binary sha differs from doc 15's (`4f8c3df8525b6a923ee634334c510a9739344e8727ccbb3a4c1a6385eb44b561`
vs `3ef09aa693f7486c6667461da4e2ad1ad8e406c02bb3915c9f9f1b9cddf1dc2d`).
`secilc` output is not byte-reproducible across different libsepol versions;
the structural metrics above are what matters. A decompile round-trip
(`checkpolicy -b -C -c 33 -o /tmp/verify.cil policy.33.perm.bin`) returned the
same 1120/1120 counts and listed `typepermissive tpvopera_t`,
`typepermissive initrc_t`, `typepermissive idtv_t` (the key domains for
touching `/mnt/browser/nettv/`).

## Runtime load succeeds on this unit

```sh
# on the TV
cp /tmp/policy.33.perm.bin /mtd_rwarea/apdat/policy.33.perm.bin
dd if=/mtd_rwarea/apdat/policy.33.perm.bin \
   of=/sys/fs/selinux/load bs=1048576 count=1
# → 252211 bytes copied, dd exit=0
```

Immediate post-load:

```text
/sys/fs/selinux/enforce       1               (unchanged; kernel global flag is still enforcing)
/sys/fs/selinux/policy sha256 44fd129a79e70d0531ac212a9f12ebeec39c5c6dc4df8b311562595156c83e56   (new — was 1459fe3888…)
```

A probe that was denied under the stock policy now succeeds:

```sh
touch /mnt/browser/nettv/enable_debug_port
# (previously "Permission denied" from initrc_t on tpvopera_t dir; now 0-byte file created as root:root)
chcon system_u:object_r:appmgr_t /tmp/xtest    # also previously denied; now OK
```

## The NetTV debug gate flips on file presence

With the permissive policy loaded, creating the file decompiled in
[doc 51](51-devview-protocol-and-qa-loader-2026-12-12.md) was straightforward:

```sh
touch /mnt/browser/nettv/enable_debug_port
```

The file now exists:

```text
drwxrwxrwx. 3 idtv idtv system_u:object_r:tpvopera_t  4096  /mnt/browser/nettv
-rw-r--r--. 1 root root                                  0  /mnt/browser/nettv/enable_debug_port   (new)
```

Side effects observed immediately after killing `./bin/browser.out` (so the
TPV Vewd/Opera engine re-initialized and re-read the gate):

- `./bin/browser.out` respawns with the same `--remote-debugging-port=9222 \
  --remote-debugging-address=0.0.0.0 --remote-allow-origins=*` flags
  (per [doc 50's](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md) WRAPPER
  shim; the respawn does not clear persistence).
- The CDP target list at `GET /json` grows a new entry of
  `type: service_worker`:

  ```json
  {
    "type": "service_worker",
    "title": "Service Worker https://app.titanos.tv/sw-custom.js",
    "url":   "https://app.titanos.tv/sw-custom.js",
    ...
  }
  ```

  The service worker was not registered on this unit before the gate file
  existed. Whether this is specific to the TITAN OS cloud launcher at
  `https://app.titanos.tv/?country=FI&language=en&deviceid=…` (the TV's
  main home page on this firmware) or a general Chromium behavior change
  associated with an elevated capability from the gate file, was not
  isolated in this session. The target is inspectable via the same
  `chrome://inspect` loopback-proxy pattern from
  [doc 50's companion guide](../guides/chrome-devtools-without-devview.md).

- **`chrome://inspect/devices` / `edge://inspect/#devices` lists the TV as
  a full remote device**, not just a CDP endpoint. Before the gate file, the
  TV only appeared as the pages listed under our socat-loopback target
  (`#LOCALHOST`); after the gate file, a new `Remote Target #192.0.2.10`
  header appears with:
  - a device label of the form
    `undefined_undefined_<MODEL> (<CHROME_VERSION>)` (same name the DIAL/eureka
    stack reports, plus the Chromium version from CDP),
  - an **`Open tab with url` text field + `Open` button** — Chrome/Edge push an
    arbitrary URL to the TV launcher through CDP's `Target.openWindow` or
    `Page.navigate`,
  - a `trace` link for remote tracing.

  Verified on hardware: typing `https://example.com` and clicking Open
  navigated the launcher's TPV TV browser to the plain example.com page on
  the TV screen. (Press Home on the remote, or kill-respawn `browser.out`
  from the root shell, to return to the cloud launcher.) This is the exact
  Partner-Portal developer flow (push dev app URL to TV), reached without
  a Partner Portal account.

- No new LAN-reachable port opened. In particular, `:7001` (the port the
  DevView docs describe for post-PIN CDP) and `:7788` (the lab unit's
  referenced CDP port) are both still closed. The file-gate on its own
  therefore does not reproduce the full DevView-approved debug mode; it is
  a *necessary but not sufficient* step in the path DevView drives once it
  receives a valid PIN response from Partner Portal. Finding out what
  DevView does on top of writing this file is still an open question
  (doc 51 "Open questions" section).

## Persistence across cold boot

The load + touch are appended to `/mtd_rwarea/apdat/customer_env.sh` (which
`/mtd_apexe/board/run.sh:461` already sources), with backups:

```sh
cp -a /mtd_rwarea/apdat/customer_env.sh \
      /mtd_rwarea/apdat/customer_env.sh.pre-permissive
# append the two-block addition below
```

Block appended to `customer_env.sh`:

```sh
# Load permissive SELinux v33 policy early.
if [ -f /mtd_rwarea/apdat/policy.33.perm.bin ]; then
    /bin/dd if=/mtd_rwarea/apdat/policy.33.perm.bin \
            of=/sys/fs/selinux/load \
            bs=1048576 count=1 2>/dev/null || true
fi

# After the permissive policy is loaded, create the NetTV debug gate file.
mkdir -p /mnt/browser/nettv 2>/dev/null
touch /mnt/browser/nettv/enable_debug_port 2>/dev/null
```

The cold-boot persistence test for this specific addition was not performed in
this session (the user's `customer_env.sh` was modified toward the end of the
run); it is expected to work for the same reason the doc-15 lab unit's does
(`run.sh` sources the same file at line 461 on both firmwares).

## Full rollback

Stock behavior restored by removing the two blocks from `customer_env.sh` and
cold-booting:

```sh
mv /mtd_rwarea/apdat/customer_env.sh.pre-permissive \
   /mtd_rwarea/apdat/customer_env.sh
rm  /mnt/browser/nettv/enable_debug_port
rm  /mtd_rwarea/apdat/policy.33.perm.bin     # optional; file is inert without the hook
# cold boot
```

The USB autoroot stick from [doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md)
remains independent recovery regardless.

## What this unblocks going forward

With the permissive policy loaded, the `window.Rpc*` calls from
[doc 51](51-devview-protocol-and-qa-loader-2026-12-12.md) that previously
returned `SR:1` from `framework-daemon`'s domain should now succeed, because
the daemon can create `tpvopera_t` files. Specifically:

- `RpcSystemFactoryNetTVDebugSet({ params: { netTVDebugFlag: 1 } })` — the
  normal "flip debug" path via the vendor's intended API. We already created
  the file by direct touch, but the RPC path's success confirms the
  previously-decompiled chain
  (`CSetupPlugin` → `CFactoryImpl` → `SocMwFactoryMgr::FactorySetNetTVDebugFlag`)
  is now unblocked end-to-end.
- `RpcSystemDebugMenuSet(...)` — the hidden debug-menu toggle; unknown whether
  it writes a similar file or triggers a different mechanism.
- `RpcFactoryEnableUartRx(...)` — possibly the serial-RX unlock. Doc 12
  marks UART RX as **DEAD** on hardware; the existence of this setter and
  the now-unblocked write path reframes the question as "does the ioctl
  succeed and reach the UART driver?" rather than "is there an API at all?".
  Not attempted in this session.

The permissive policy also unblocks the public repo's
[doc 15](15-selinux-runtime-control.md) class of experiments on this unit
(`mounton` over `appmgr_t`/`tpvopera_t` targets, etc.), as well as any
forthcoming payload that writes to directories outside the `apdat_t` /
`initrc_t`-accessible set.

## Safety

- No boot-chain, eMMC, or FDT writes.
- No firmware flash.
- The policy file + hook live entirely in `/mtd_rwarea/apdat/`.
- Rollback is a single `mv` and a `rm`.
- `getenforce` continues to report `Enforcing` (per doc 15, the kernel global
  flag can't be flipped from this build); the permissive policy only disables
  *per-type* enforcement.
- The USB autoroot stick remains independent recovery regardless.

## Open questions

- What DevView does *on top of* writing `/mnt/browser/nettv/enable_debug_port`
  after a successful Partner-Portal PIN exchange that opens `:7001`. A
  `fetch()` monkey-patch in the DevView target's DevTools Console would
  surface this without needing a Partner-Portal account; not attempted.
- Whether the Service Worker that appears at `https://app.titanos.tv/sw-custom.js`
  carries additional capabilities (push subscriptions, background sync,
  caches) that are only registered when the gate file is present. Not
  isolated against other confounders in this session.
- Whether `RpcFactoryEnableUartRx(1)` under the permissive policy actually
  flips serial RX from DEAD to active on this hardware, or whether that gate
  is further downstream (kernel driver / board design).

## Files referenced

- `/etc/selinux/targeted/policy/policy.30` — stock on-disk policy, byte-identical
  to the public lab (sha `b006903773993f56…`).
- `/sys/fs/selinux/policy` — live kernel export: `1459fe3888…` (stock) →
  `44fd129a79…` (after permissive load).
- `/mtd_rwarea/apdat/policy.33.perm.bin` — the built permissive binary, 252,211 B.
- `/mtd_rwarea/apdat/customer_env.sh` — persistence hook (loader + touch block).
- `/mtd_rwarea/apdat/customer_env.sh.pre-permissive` — backup for rollback.
- `/mnt/browser/nettv/enable_debug_port` — the NetTV debug gate file; 0 bytes;
  presence = enabled.
