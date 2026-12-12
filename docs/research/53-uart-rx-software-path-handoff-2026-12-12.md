# UART RX software path mapped on V056.010.026.001 — handoff for hardware verification

Status: **REPORTED (software only).** The maintainer and this reporter have
not verified the hardware RX side. Doc 12 lists UART RX as **DEAD** based on a
25-second typed window on the hardware with the stock policy. This note maps
the RPC + native chain that *should* flip the RX gate once SELinux is
permissive, with doc 52's loaded policy. **Hardware verification needs
someone willing to open their TV and probe `SERV.U`.**

Target:

| Field | Value |
| :--- | :--- |
| Model | Philips `50PUS7810/12` |
| Chassis | `TPN256E` |
| Firmware | `TPN256E_V056.010.026.001` |
| Scope | Owner-authorized software mapping; no hardware probing performed. |

## Why this is a separate note

Doc 12's "Serial `SERV.U`" row says:

> Serial `SERV.U` TX works; **RX never received a byte** across a 25 s typed
> window. Serial break does not interrupt XBoot.

That's a hardware-side observation. Reading the running TV from software
shows the *software* side is a simple gate behind a factory RPC:

```
Rpc name           native chain
---------------    --------------------------------------------------------
                   setup.factory.EnableUartRx    (set, in `libsetupplugin.so`)
                   setup.factory.UartRxModeGet   (get, same plugin)

CSetupPlugin::SetFactoryUartMode(Json*)
  → safeReadInt(json, "FactoryUartMode", &flag)     — key confirmed by strings + GET response
  → CFactoryImpl::SetFactoryUartMode(int)
      → SocMwFactoryMgr::setFactoryUartMode(int)    (libsocmw.so)
          → TTUI_FACT_SetUartMode(int)              (undefined in libsocmw;
                                                     resolved from a lower lib)
```

In addition, `libsocmw.so` contains **`Factory_Cmd_Impl_CheckUartRxCommand`**
(local symbol, 780 bytes of code). That's a command-parser the UART driver's
RX-ready callback would reasonably dispatch to. Its presence means a real
protocol listener is wired on the RX path, not just a stub that drops bytes.

## What the software side looks like today (stock vs permissive)

On this unit under the **stock** policy, from a `persist_root.sh` `initrc_t`
shell:

| Call | Result |
| :--- | :--- |
| `RpcFactoryUartRxModeGet()` | `SR:0 {FactoryUartMode: 0}` |
| `RpcFactoryEnableUartRx({ params: { FactoryUartMode: 1 } })` | `SR:1` — same denial chain as the NetTV debug flag set in doc 51: `framework-daemon`'s domain couldn't complete the write (a file touch or an ioctl under a type `initrc_t` has no `write` on). |

Under the **v33 all-permissive** policy loaded in doc 52, the equivalent class
of write for the NetTV debug flag was shown to succeed. **The UART setter was
NOT exercised in this session by request** — the user chose to leave the test
to someone with hardware access, since without probing the `SERV.U` pads
there is no way to tell whether a successful `FactoryUartMode:1` flip actually
re-enables the UART driver's RX FIFO or whether the gate is further
downstream.

## The test anyone with hardware can run

Prereqs (all from this PR):

- Root persistence installed per [doc 50](50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md).
- v33 permissive policy loaded per [doc 52](52-permissive-v33-and-nettv-debug-gate-2026-12-12.md).
- A USB-TTL adapter on the `SERV.U` header per [doc 07](07-hardware-serv-u.md)
  (3-pin, 115200 8N1 per `inittab`).
- Terminal of choice (minicom, picocom, screen) on the PC side.

Software gate flip, from a JS console attached via the CDP wrapper in doc 50:

```js
// Set
(async () => {
  try {
    const r = await RpcFactoryEnableUartRx({ params: { FactoryUartMode: 1 } });
    console.log("SET:", r);
  } catch (e) { console.log("SET error:", e); }
})()

// Verify
(async () => {
  console.log("GET:", await RpcFactoryUartRxModeGet());
})()
```

Expected under the permissive policy: GET → `{FactoryUartMode: 1}`. Repeat
doc 12's RX test with `FactoryUartMode:1`. If serial RX now takes bytes and
hits `Factory_Cmd_Impl_CheckUartRxCommand`'s command parser, the "DEAD"
label in doc 12 should be reframed: the gate is **software (policy +
runtime flag)**, not hardware/boot.

If RX still doesn't take bytes with the flag set, the gate is lower:
- UART driver may ignore RX unless a kernel command-line option is set
  (doc 15 explicitly notes the kernel command line is in the FDT/ATF, not
  in NVM).
- Board/pad may be physically wired for TX-only.
- `TTUI_FACT_SetUartMode` may need additional ioctls we haven't traced
  (the function is undefined in `libsocmw.so` — it resolves out to a
  lower lib not analysed here; worth tracing next).

Either way: the symmetric setter exists, the parser exists, the RPC path
works end-to-end under the permissive policy. **Doc 12's "DEAD" merits a
retest** by someone with the hardware.

## Follow-up: permissive policy did NOT lift SR:1 on the Set

Tested 2026-12-12 under the loaded v33 permissive policy from doc 52 (same
session):

```text
> await RpcFactoryEnableUartRx({ params: { FactoryUartMode: 1 } })
  win-manager SR:{"id":"34b14443-...","method":"setup.factory.EnableUartRx","params":{"FactoryUartMode":1}}
  SR: 1    SET error: undefined
> await RpcFactoryUartRxModeGet()
  SR: 0    {FactoryUartMode: 0}        ← unchanged
```

So the gate is **not SELinux at this layer**. The `framework-daemon` domain's
write permission that doc 51's gate file trip-wire pattern exposed, and that
doc 52's permissive policy lifted, is a necessary condition but not
sufficient for this call.

What this leaves as the plausible gate:

- `CSetupPlugin::SetFactoryUartMode` may have a `FactoryModeEnable != 0` check
  (common pattern in the plugin's factory setters; not disassembled in detail).
  `RpcFactoryModeEnableGet()` reports 0 on this unit; that may be the single
  bit that gates the whole factory setter surface, not just UART.
- `SocMwFactoryMgr::setFactoryUartMode` (124 B, disassembled) is a thin
  wrapper: it always returns 0 and just calls `TTUI_FACT_SetUartMode(flag, 0)`.
  The deeper validation, if any, is inside `TTUI_FACT_SetUartMode` (undefined
  in `libsocmw.so`, resolved from a lower lib) or in the plugin layer above.
- Kernel-side check on the UART driver (unlikely to be reached before the
  software-side check).

Next step for anyone pursuing this:

1. Enable factory mode first:
   `await RpcFactoryModeEnableSet({ params: { FactoryModeEnable: 1 } })`
   (expected to need the same permissive policy at least). Verify with
   `RpcFactoryModeEnableGet()`.
2. Re-run the UART Set. If it now flips to SR:0 with
   `{FactoryUartMode: 1}`, factory mode was the gate.
3. Then the hardware test from the previous section.
4. If it still fails after factory mode, trace `TTUI_FACT_SetUartMode` — its
   import comes from one of the TTUI libraries one directory up from
   `libsocmw.so`; that's where the deeper check lives.

Rollback for factory mode: `RpcFactoryModeEnableSet({ params: { FactoryModeEnable: 0 }})`. Factory
mode can change TV behavior subtly (menus, telemetry, reporting); leave it
off outside the test window.

## Rollback

Same as doc 52's rollback — remove the permissive-policy load + gate-file
blocks from `customer_env.sh` and cold-boot. The UART RX flag is runtime
state only; it does not persist across cold boot by itself.

## What to put in a hardware-verification note

When reporting the result back, include:

- Exact firmware (`TPN256E_V???`).
- `FactoryUartMode` before and after the Set, plus the `SR:` log lines.
- UART test: tx-only check first (echo a known ASCII string over serial while
  the TV is booting; confirm existing doc-12 behaviour); then an RX test with
  a controlled input (e.g. a factory command string) and the kernel log tail
  (`dmesg -w`) to see whether `Factory_Cmd_Impl_CheckUartRxCommand` logs
  anything on the TV side.

## Files referenced

- `/mtd_apexe/board/mframework/tvfw/rpc_plugins/01/libsetupplugin.so` —
  `CSetupPlugin::{Set,Get}FactoryUartMode`, `CFactoryImpl::{Set,Get}FactoryUartMode`
- `/mtd_apexe/board/lib/libsocmw.so` — `SocMwFactoryMgr::{set,get}FactoryUartMode`,
  `Factory_Cmd_Impl_CheckUartRxCommand` (local, 780 B), `TTUI_FACT_SetUartMode`
  (undefined, resolved from a lower library)
- `/sys/fs/selinux/policy` — must be the permissive v33 from doc 52
  (`44fd129a79…` after load on this unit)

Related:

- [Doc 07 — Hardware `SERV.U`](07-hardware-serv-u.md) — the RX-dead observation.
- [Doc 12 — Verified findings and dead ends](12-verified-findings-and-dead-ends.md) — the "RX never received a byte" row.
- [Doc 15 — SELinux runtime control](15-selinux-runtime-control.md) — the policy mechanism.
- [Doc 51](51-devview-protocol-and-qa-loader-2026-12-12.md) + [Doc 52](52-permissive-v33-and-nettv-debug-gate-2026-12-12.md) — the SR:1 → permissive-flip chain that informs the analogous prediction for the UART setter.
