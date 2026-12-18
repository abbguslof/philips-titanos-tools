# 65 — appmgr `__INI_ParseGID` SHORTCUT null-deref; `state_of_initialize=STOP` is the safe workaround (V056.010.035.001)

Date: 2026-12-18
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS,
kernel `6.1.124-gd063554eebf5-ab6`, running **V056.010.035.001**. All findings
are from the author's own unit under authorized research. No keys, certificates,
or device identifiers are reproduced here (ADR 0001/0004/0007).

Status: **REPORTED** (live-reproduced on the author's unit; crash observed twice
and recovered from, workaround observed live, not independently reproduced by
this repo's maintainer).

## 1. Verdict

`com.nvt.appmgr` v2.0.141 (the `--applist` daemon that reads
`/mtd_apexe/board/data/nvt.app.ini` at boot) **crashes with SIGSEGV** if any
enabled app of type SHORTCUT names a `shortcut_target` that was removed from the
manager's app table. The missing NULL check is in
`__INI_ParseGID(__AM_Application*)` — the lookup can return NULL and the next
statement copies 128 bytes starting at `NULL + 16`.

On a stock 50PUS7810/12 the config-level trigger is
`[apps] nbrowser=y` → `nbrowser=n`: appmgr crashes on the first enabled SHORTCUT
(`airserver_browser`, line 85), never recovers, and the TV boots to a headless
state — Cactarium alive, Dropbear SSH alive, no weston, no Titan UI.

The safe way to take `nbrowser` out of the launch set is **not** `[apps]
nbrowser=n`. Keep `nbrowser=y` and set `[nbrowser] state_of_initialize=STOP`.
The app stays registered for lookups; appmgr never spawns it. Reclaims
**~290 MB** of RSS from the HbbTV browser tree on this unit. Verified live.

## 2. The function

`__INI_ParseGID` at offset `0xc15ac` (Thumb) in the stripped binary
`/mtd_apexe/board/com.nvt.appmgr/com.nvt.appmgr`. Ghidra 12.2 pseudocode:

```c
void __INI_ParseGID(__AM_Application *app) {
    // ... walk /etc/group with getgrent(); fill app->gids[0..0x20]
    //     from entries whose gr_name == app->group_name (at app+0xb8)
    //     or where app->group_name appears in gr_mem[] ...

    if (*(int*)(app + 8) == 2) {                                  // type == SHORTCUT
        iVar2 = _MGR_LookupApplication(&m_manager,
                                       (char*)(app + 0xe62));     // = shortcut_target
        for (local_14 = 0; local_14 < 0x20; local_14 = local_14 + 1) {
            *(u32*)(app + (local_14 + 4) * 4) =
                *(u32*)(iVar2 + (local_14 + 4) * 4);              // no NULL check
        }
    }
    return;
}
```

The 32-slot copy at the bottom is what faults. When `shortcut_target` names an
app that `[apps]` set to `=n`, `_MGR_LookupApplication` returns NULL, `iVar2 = 0`,
and the first iteration reads `*(u32*)(0 + 16)`.

Crash PC `0xc16d0`; instruction (Thumb disasm) `ldr.w r1, [r3, r2, lsl #2]`
with `r3 = NULL` and `r2 = 4`. Linux reports `BadVa = 0x00000000` because the
first 4 KiB page is unmapped and the ARM fault handler reports the page base
rather than the exact offset for a fault inside page 0. The ErrorDetails match
exactly:

```
Process   = /mtd_apexe/board/com.nvt.appmgr/com.nvt.appmgr (542)
Exception = exc (si_signo=11, si_code=-6)
Error     = SIGSEGV: segmentation fault
PC        = 0x000C16D0
BadVa     = 0x00000000
```

Symbolic stack: `__INI_ParseGID +0x123` ← `__INI_Parse_AppConf +0x81c` ←
`__INI_ReadApp +0x372` ← `__INI_ReadConf +0x1f26` ← `main +0x27a`.

## 3. Trigger on this stock firmware

Philips's stock `nvt.app.ini` on V056.010.035.001 declares **32 apps** whose
`[section] property=SHORTCUT shortcut_target=nbrowser` — HbbTV channel-triggered
web wrappers (DVB-I, FVP opapps, AirPlay browser hand-off, etc.). Nine are
enabled by default via the `[apps]` on/off list at the top of the file:

```ini
[apps]
...
nbrowser=y
airserver_browser=y      # SHORTCUT -> nbrowser
dvbi=y                   # SHORTCUT -> nbrowser
hbbtv.dvbi.app=y         # SHORTCUT -> nbrowser
hbbtv=y                  # SHORTCUT -> nbrowser
hbbtv.fvp.apps=y         # SHORTCUT -> nbrowser
generic=y                # SHORTCUT -> nbrowser
hbbtv.fvp.ipchannel=y    # SHORTCUT -> nbrowser
opapp.fvp.opchannel=y    # SHORTCUT -> nbrowser
opapp.fvp.ipchannel=y    # SHORTCUT -> nbrowser
```

Flipping `nbrowser=y` → `nbrowser=n` deregisters `[nbrowser]`. appmgr then
crashes while parsing the first enabled shortcut after that (`airserver_browser`
at line 85). Reproduced live twice; both times appmgr (`pid 542`) SIGSEGV'd at
the identical PC; neither restart attempt recovered because appmgr ran the same
code on the same ini. Nothing else supervises appmgr on this build, so the TV
booted to a headless state with ~6 `idtv`-uid processes and no weston.

## 4. Safe workaround

Keep `nbrowser` registered but STOPPED. Single-line change to `[nbrowser]`:

```ini
[nbrowser]
index=0x200
name=nbrowser
property=IPCKEY|SUSPEND|RE
program=/mtd_apexe/board/com.nvt.opera/nvt_opera_wayland.sh
args={"bg-mode":false}
state_of_initialize=STOP      # was BG
state_of_switch_on=BG         # unchanged (preserves on-demand launch)
state_of_switch_off=BG        # unchanged
```

`STOP` is a well-trodden state in this same ini — 14 apps already use
`state_of_initialize=STOP`, with `[youtube]` as the archetype
(`state_of_initialize=STOP, state_of_switch_on=FG`: not launched at boot, only
on user click). After the change, `[nbrowser]` is parsed into `m_manager` so
`__INI_ParseGID`'s 32-slot copy succeeds for all nine enabled SHORTCUT referrers;
appmgr never spawns nbrowser at boot, and a shortcut activation (e.g. an
AirPlay sender that hands off a URL) can still bring it up on demand.

Apply via the `/swdl/telnet/telnetd` persistence slot — the same seam as doc 24.
The master script bind-mounts an override ini over the read-only squashfs path
before appmgr starts:

```sh
# in /swdl/telnet/telnetd, before 'root_boot launched'
if [ -f /swdl/telnet/nvt.app.ini ] && [ -f /mtd_apexe/board/data/nvt.app.ini ]; then
    /bin/mount -o bind /swdl/telnet/nvt.app.ini /mtd_apexe/board/data/nvt.app.ini
fi
```

The guard on both paths keeps the hook inert if the override is removed. Soft
rollback: `rm /swdl/telnet/nvt.app.ini` and reboot. Hard rollback: restore the
previous `/swdl/telnet/telnetd` and reboot.

## 5. Measured impact

Verified on 50PUS7810/12 V056.010.035.001 (same unit, same boot, one reboot
between measurements):

| Metric | Stock (`BG`) | After `STOP` |
| :--- | :--- | :--- |
| `pidof nbrowser` | running | empty |
| Memory used | ~643 MB | ~352 MB |
| Memory available | ~800 MB | ~1040 MB |
| Reclaimed | — | **~290 MB** |
| appmgr health | running | running |
| CDP `:9222` (Titan UI) | up | up |
| idtv-uid procs post-boot | normal | normal |
| Boot to Titan UI | normal | normal |

Boot flow after the change: master.log records the bind-mount before appmgr
starts; appmgr reads the override; `[nbrowser]` parses with
`state_of_initialize=STOP`; the nine enabled SHORTCUT sections resolve cleanly;
the HbbTV browser tree never spawns.

## 6. Reference: Vizio handling

Vizio's shipped `nvt.app.n84001.wayland.ini` (NT72690 FUR 7.2, 8.1, 8.2 — same
appmgr v2.0.075 / libnam 1.2.18 binary across all three) sets `nbrowser=n`
cleanly because it also sets `=n` on the 26 shortcut apps that reference
nbrowser. Target and all referrers go together, so no dangling lookup is
possible. Vizio's `nvt.app.n2200.ini` keeps `nbrowser=y`. Neither Vizio template
exercises the bug, which is likely why it has survived into v2.0.141 (and
likely earlier builds, though not checked).

Philips's OEM customization keeps the 32 HbbTV shortcuts live even on models
that deployments-at-rest don't exercise, which is what makes
`[apps] nbrowser=n` unsafe on these units.

## 7. Hardening recommendation (vendor)

Trivial, binary-ABI-neutral fix in `__INI_ParseGID`:

```c
if (*(int*)(app + 8) == 2) {
    target = _MGR_LookupApplication(&m_manager, (char*)(app + 0xe62));
    if (!target) {
        // Log once, leave gid list empty, keep booting.
        return;
    }
    for (int i = 0; i < 0x20; i++)
        *(u32*)(app + (i+4)*4) = *(u32*)(target + (i+4)*4);
}
```

This turns a fatal boot-crash on a config-level mistake into a log line and
keeps the rest of the ini parseable. It also hardens the daemon against any
future OEM ini that accidentally dangles a SHORTCUT — including the trivial
upgrade failure mode where an OEM disables a target without updating its
shortcut referrers.

## 8. Reproduction steps

Starting state: rooted TPN256E on V056.010.035.001 with the `/swdl/telnet/telnetd`
persistence slot in use. All work is local; nothing hits flash.

1. Pull the live ini to the workstation:
   `ssh tv cat /mtd_apexe/board/data/nvt.app.ini > /tmp/orig.ini`
2. Build an override that changes **only** `[nbrowser]`'s
   `state_of_initialize=BG` to `state_of_initialize=STOP`. Diff must be one line.
3. Push: `cat override.ini | ssh tv 'cat > /swdl/telnet/nvt.app.ini && chmod 644 /swdl/telnet/nvt.app.ini'`.
4. Add the bind-mount block (§4) to `/swdl/telnet/telnetd` if it isn't already
   present, keeping both `[ -f ... ]` guards.
5. Reboot via JointSpace or the local Cactarium `/api/tv/reboot`.
6. Verify: `pidof nbrowser` empty, `free -m` shows ~290 MB more available,
   master.log records the bind, no new files under `/tmp/core_process_*`.

Rollback: `ssh tv rm /swdl/telnet/nvt.app.ini` then reboot; the bind is skipped
on next boot and the stock ini is read.

## 9. Scope and limits

- **App layer only.** No root escalation, no firmware change, no boot-chain
  interaction. Nothing persists outside `/swdl/`.
- **HbbTV shortcuts remain parseable** but will spawn nbrowser on activation
  under this workaround. For users who never trigger HbbTV flows, nbrowser
  stays dead for the lifetime of the boot.
- **Not a security finding.** The crash needs write access to
  `nvt.app.ini` (or to the `/swdl/telnet/` override), which already requires
  root. It's a Novatek SDK robustness bug, not a vulnerability.
- Observed on `v2.0.141` of `com.nvt.appmgr`. The byte-identical Vizio
  v2.0.075 binary has the same decompiled control flow at the same offsets,
  but Vizio's ini never triggers it (§6). Earlier Philips appmgr builds have
  not been checked.
