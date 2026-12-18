# 66 — appmgr debug CLI: INI unlock + in-memory EOF-flag clear to defeat a Novatek init-order bug (V056.010.035.001)

Date: 2026-12-18
Target: Philips 50PUS7810/12, chassis TPN256E, Novatek NT72690 SoC, Titan OS,
kernel `6.1.124-gd063554eebf5-ab6`, running **V056.010.035.001**. All findings
are from the author's own unit under authorized research. No keys, certificates,
or device identifiers are reproduced here (ADR 0001/0004/0007).

Status: **REPORTED** (live-reproduced on the author's unit; debug CLI unlocked
and multiple commands executed with verified side effects; not independently
reproduced by this repo's maintainer).

## 1. Verdict

`com.nvt.appmgr` v2.0.141 ships with a complete interactive debug CLI
(`AM_Class::DBG_InputCommand` in libappmgr.so at offset `0x349a8`). It is
**gated off by default** on Philips firmware by two things:

1. **An INI config switch** — two lines in `nvt.app.ini`'s `[config]` section
   are commented out on stock Philips (vendor comment: "Default normal version
   mark it, Amazon secure version add login feature need open this config to
   use nvtlogindebug"). Uncommenting them redirects appmgr's `stdin` from
   `/dev/console` to a world-writable FIFO at `/tmp/stdin.appmgr`.

2. **A Novatek init-order bug** — even after uncommenting, the CLI still does
   not respond, because the `dbg_input` reader thread is spawned **before**
   `__INI_ReadConf` runs. By the time the INI's stdin redirect takes effect,
   glibc's `stdin` FILE* has already cached an `_IO_EOF_SEEN` flag from an
   initial `fgets` on the empty `/dev/console`, and Novatek's loop never calls
   `clearerr(stdin)`. Every subsequent `fgets` returns NULL without issuing a
   `read()`, so commands written to the FIFO are never read.

A **one-shot in-memory fix** (`/proc/$PID/mem` write to clear bit `0x0010` in
the stdin FILE*'s `_flags`) unblocks the thread. After that, the CLI accepts
and executes commands; side effects are observable from userspace. Verified
live.

Scope: app-layer only. No root escalation, no firmware change, no boot-chain
interaction. The CLI itself requires root (write access to `/swdl/telnet/`
and `/proc/*/mem`).

## 2. The INI switch

Two commented lines in the `[config]` section of
`/mtd_apexe/board/data/nvt.app.ini` (lines 48/49 on 035):

```ini
#Default normal version mark it, Amazon secure version add login feature need open this config to use nvtlogindebug
#appmgr_stdin_path=/tmp/stdin.appmgr
#redirect_appmgr_stdin=y
```

Uncomment both. Both strings are observed at `0x16921c` / `0x169234` /
`0x169248` in the stripped `com.nvt.appmgr` binary, referenced from
`__INI_ReadConf` at `0xbae6c`. When set, appmgr `mkfifo`s the path and `dup2`s
it onto file descriptor 0.

Confirmed on our unit after reboot:

```
$ ssh tv 'ls -la /tmp/stdin.appmgr; APPMGR=$(pidof com.nvt.appmgr); ls -la /proc/$APPMGR/fd/0'
prw-rw-rw-. 1 root root 0 Dec 18 09:54 /tmp/stdin.appmgr
lr-x------. 1 root root 64 Dec 18 09:54 /proc/554/fd/0 -> /tmp/stdin.appmgr
```

## 3. The Novatek init-order bug

`main()` in `com.nvt.appmgr` (entry near `0xb696e`) does, in this order:

1. Spawns the `dbg_input` thread (`std::thread::thread(__DBG_Thread)`, named
   via `__APP_SetThreadName(&am_debug_task, "dbg_input")`).
2. Calls `__INI_ReadConf`, which reads the stdin-redirect config and performs
   the `dup2` onto fd 0.
3. `dlopen`s `libappmgr.so` and resolves `AMMGR_Input`.

The `dbg_input` thread runs this loop (decompiled, identifier names from
analysis):

```c
void __DBG_Thread(void) {
    char buf[256];
    while (1) {
        char *p = NULL;
        do {
            __TXT_GetString(buf, 256);  /* fgets(stdin) with 100 ms usleep */
            p = buf;
        } while (p == NULL);
        if (lib_Input) {
            int handled = (*lib_Input)(&p, &app) ^ 1;
            if (handled) __TXT_SendString(app, p);
        }
    }
}

static void __TXT_GetString(char *buf, unsigned size) {
    memset(buf, 0, size);
    while ((p = fgets(buf, size, stdin)) == NULL) usleep(100000);
    fputc('\n', stdout);
}
```

Because the thread starts **before** step 2, the first `fgets(stdin)` runs
against the pre-redirect fd 0 (`/dev/console`, which on this hardware returns
EOF immediately). glibc sets `_IO_EOF_SEEN` on the stream. When the INI
redirect later `dup2`s a FIFO over fd 0, the stream's cached flag is **not**
cleared; every subsequent `fgets` sees the EOF flag and returns NULL without
syscalling. The thread spins in `usleep(100000)` forever.

Verified directly:

- `dbg_input` thread's `/proc/$PID/task/*/wchan` is permanently
  `hrtimer_nanosleep`.
- Writing bytes to the FIFO does not grow `/proc/$APPMGR/io`'s `rchar`.
- Reading `_flags` from `*stdin` shows `0xfbad2298` — the `0xfbad0000` prefix
  is glibc's `_IO_MAGIC`, confirming the FILE struct address; the low byte
  `0x98 = 0b10011000` includes bit `0x10` (`_IO_EOF_SEEN`).

Vizio's shipped `com.nvt.appmgr` v2.0.075 (binary-identical across FUR 7.2 /
8.1 / 8.2) has the same decompiled `__DBG_Thread` and `__TXT_GetString`, so
the bug is upstream Novatek and not a Philips regression. Its practical
impact is OEM-specific: it bites any build whose `/dev/console` is detached
at appmgr start (a headless TV without serial RX, like TPN256E; see note
07's TESTED-NEGATIVE result on the physical `SERV.U`).

## 4. The in-memory fix

Write to `/proc/$APPMGR/mem` to clear bit `0x0010` in `stdin`'s `_flags`.
Addresses on V056.010.035.001 (byte-identical to 026):

| Item | Value |
| :--- | :--- |
| `libc.so.6` map base | `0xf7b80000` |
| `stdin` symbol offset | `0x120df0` |
| `&stdin` virt addr | `0xf7ca0df0` |
| `*stdin` (observed) | `0xf7ca0670` |
| `_flags` before | `0xfbad2298` |
| `_flags` after (bit `0x10` cleared) | `0xfbad2288` |

One-shot script (busybox-compatible; busybox `dd` doesn't accept hex
operands, so everything is in decimal):

```sh
APPMGR=$(pidof com.nvt.appmgr)
# 1. Read FILE* pointer value at &stdin (4 bytes little-endian)
RAW=$(dd if=/proc/$APPMGR/mem bs=4 count=1 iflag=skip_bytes skip=4157214192 \
      2>/dev/null | od -A n -t x1 -N 4 -v | tr -d ' \n')
B0=${RAW:0:2}; B1=${RAW:2:2}; B2=${RAW:4:2}; B3=${RAW:6:2}
STDIN_PTR=$(printf "%d" "0x$B3$B2$B1$B0")

# 2. Read _flags at *stdin
RAW2=$(dd if=/proc/$APPMGR/mem bs=4 count=1 iflag=skip_bytes skip=$STDIN_PTR \
       2>/dev/null | od -A n -t x1 -N 4 -v | tr -d ' \n')
F0=${RAW2:0:2}; F1=${RAW2:2:2}; F2=${RAW2:4:2}; F3=${RAW2:6:2}
FLAGS=$(printf "%d" "0x$F3$F2$F1$F0")

# 3. Clear bit 0x10 and write back
NEW=$((FLAGS & ~16))
NB0=$(printf "%02x" $((NEW & 255)))
NB1=$(printf "%02x" $(((NEW >> 8) & 255)))
NB2=$(printf "%02x" $(((NEW >> 16) & 255)))
NB3=$(printf "%02x" $(((NEW >> 24) & 255)))
printf "\\x$NB0\\x$NB1\\x$NB2\\x$NB3" | \
  dd of=/proc/$APPMGR/mem bs=4 count=1 oflag=seek_bytes seek=$STDIN_PTR \
     conv=notrunc 2>/dev/null
```

The fix is **one-shot and per-appmgr-instance**. It survives app launches,
state changes, and the `log4` kernel-printk flip, but is lost when appmgr
itself restarts or on reboot. A supervising script that polls for
`pidof com.nvt.appmgr` and re-applies the fix after each appmgr start would
make it persistent.

## 5. Verified commands

The decoded command set from `__TXT_GetString` + `AM_Class::DBG_InputCommand`:

| Command | Effect |
| :--- | :--- |
| `?` | Print help (NOVATEK APPMGR version banner + command list). To stdout. |
| `!` | Print `_DBG_PrintMgrStatus(manager)` dump. To stdout. |
| `#` or `sh` | `_ACT_Shell()` (gated by `/mtd_apdat/disable_sh_command.txt`; present on retail → "not support # enter shell"). |
| `$` | `_DBG_ListAppsInfo(NULL)` — all apps. To stdout. |
| `$<app>` | `_DBG_ListAppsInfo(name)` — one app. |
| `@` | Menu to pick debug app. |
| `@<app>` | Set `<app>` as current debug app. |
| `<app>data` | Force-send `data` to the app's stdin FIFO (`/tmp/stdin.<name>`). |
| `debugd` | `_MNU_DebugDaemon` — enter debug mechanism submenu. |
| `ir` (no arg) | Toggle "IR blocked" state. |
| `ir 0xXXXX` | `HID_SimIrInput(sym, NULL)` — inject a DFB key symbol. |
| `sim` or `sim <file>` | Toggle IR simulation (replay from file). |
| `on` / `off` / `init` / `stop` | Call `APP_SwitchApp(..., FG/BG/STOP/..., argv)` on a menu-chosen app index. |
| `net` | `_DBG_CheckNetwork()` — probe internet. |
| `log` | `DBG_SetConsoleLog(true, default)` + `system("echo 7 4 1 7 > /proc/sys/kernel/printk")`. |
| `logN` (N=0..4) | `DBG_SetConsoleLog(true, N)` + `system("echo 0 0 0 0 > /proc/sys/kernel/printk")`. |
| `dfbkey` | Toggle DFB key-grab (`HID_SetDfbKeyGrab`). |
| `iniXXX` | `_DBG_PrintSetting("XXX")` — print ini section `[XXX]`. |

**Verified side effects on our unit** after the memory poke (writer kept open
via `exec 3>/tmp/stdin.appmgr`):

- `log4\n` → `/proc/sys/kernel/printk` flipped from `1 4 1 7` → `0 0 0 0`.
- `net\n` → `/proc/$APPMGR/io` `rchar` grew ~25 KB (internal network probe).
- `inidebug\n` → `rchar` grew (ini section printer walked `[debug]`).
- `dbg_input` thread transitioned from permanently-stuck `hrtimer_nanosleep`
  to the normal poll pattern (short fgets reads between 100 ms `usleep`s).

## 6. Limitations on retail Philips

- **stdout is `/dev/console`.** All print-only commands (`?`, `$`, `!`,
  `inidebug`, shell error prints) write to it. On this TV with no live serial
  RX (doc 07) the output is not readable over SSH. Only commands with
  observable side effects (`log`, `net`, `ir`, `on/off`, state transitions)
  produce visible results.
- **Log4cxx file sink is configured but never fed.** The log4cxx config at
  `/mtd_apexe/board/com.nvt.appmgr/log4cxx.properties` attaches a
  `RollingFileAppender` for `log4j.logger.appmgr=TRACE` writing to
  `/mtd_rwarea/logger/appmgr.log`. The NLogger wrapper
  (`_ZL18__LoggerCpp_appmgr`) in libappmgr.so, however, calls `printf(stdout)`
  for each log level (we see the format strings `T %s: %s\n`, `D %s: %s\n`,
  etc. in libnlogger's `.rodata`). Log output never reaches the file sink; the
  file is 84 bytes of pre-boot content and stays there regardless of log
  level. Fixing this requires redirecting stdout as well (not covered here).
- **The CLI runs as `root`** (appmgr's uid). Anyone able to write to
  `/tmp/stdin.appmgr` can reach `DBG_InputCommand` and e.g. force an app into
  FG with arbitrary argv. Default perms on the FIFO are `0666`. This is a
  local-root-only concern on a device whose only writers are root-run system
  services — it is not reachable from an unprivileged app — but is worth
  documenting.

## 7. Hardening (vendor)

Trivial, binary-neutral fixes for Novatek:

1. In `com.nvt.appmgr` `main()`, start the `dbg_input` thread **after**
   `__INI_ReadConf` returns. This eliminates the EOF race entirely.
2. In `__TXT_GetString`, call `clearerr(stdin)` at the top of each iteration
   or after each NULL return — then `fgets` will pick up fresh FIFO writes
   even across writer closes.
3. Consider gating the FIFO behind a Unix-domain-socket path protected by
   per-process credentials, or at least `chmod 0600` the FIFO. Current
   world-writable FIFO on a root-held path is fine on retail but a code-smell.

## 8. Reproduction (own hardware)

Starting state: rooted TPN256E on V056.010.035.001 with the `/swdl/telnet/`
persistence slot in use.

1. Build an `nvt.app.ini` override from the live file, uncomment
   `appmgr_stdin_path=/tmp/stdin.appmgr` and `redirect_appmgr_stdin=y`
   (lines 48/49 on 035). Diff is exactly two lines.
2. Push to `/swdl/telnet/nvt.app.ini` with `sync` + `echo 3 > /proc/sys/vm/drop_caches`
   (an unsynced write can be lost when the subsequent reboot takes the TV
   down before the writeback — observed on this unit).
3. Reboot. The `/swdl/telnet/telnetd` bind-mount block (doc 24-style) places
   the override over `/mtd_apexe/board/data/nvt.app.ini`.
4. Verify `/tmp/stdin.appmgr` exists as a `prw-rw-rw-` FIFO and
   `/proc/$(pidof com.nvt.appmgr)/fd/0` symlinks to it.
5. Run the memory-poke script from §4.
6. Open a persistent writer and send commands:

```sh
ssh tv '(
  exec 3>/tmp/stdin.appmgr
  printf "log4\n" >&3
  sleep 1
  printf "net\n" >&3
  sleep 2
  exec 3>&-
)'
```

7. Check `/proc/sys/kernel/printk` for the `0 0 0 0` change and
   `grep rchar /proc/$(pidof com.nvt.appmgr)/io` for byte-count growth.

Rollback: remove `/swdl/telnet/nvt.app.ini` and reboot; the bind guard in
`telnetd` section 1c short-circuits when the source is missing.

## 9. Scope and limits

- App layer only. No root escalation (appmgr is already `root`, and the fix
  requires write to `/proc/*/mem` which is itself root-only).
- Binary signatures observed: `com.nvt.appmgr` sha256
  `e5f02e20…`, `libappmgr.so` sha256 `8d609ee2…`, `libnlogger.so` sha256
  `e96712ce…`, `libc.so.6` map base `0xf7b80000`; all byte-identical between
  firmware V056.010.026.001 and V056.010.035.001. Different builds will
  need address recomputation.
- Not a security finding. The CLI is a vendor-supported debug path that the
  Philips retail firmware chose to compile in and gate. We documented the
  gate and a bug in the gate; we did not escape any boundary.
