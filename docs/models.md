# Supported models

The `55PUS8000/12` is the verified lab. Other models are external reports with
different limits. Do not copy the 8000 bootchain or kernel carrier to a field
unit.

| Model | Chassis | Firmware | Status | Report |
| :--- | :--- | :--- | :--- | :--- |
| **55PUS8000/12** | `TPA256E` / `TPN256E` (service manual `SPN25.6E LA`) | `TPN256E_V056.010.032.001` (earlier `236.191`) | **VERIFIED (lab)** | [USB root](guides/usb-autoroot.md), [persistence](guides/persistent-root.md), [kernel carrier](research/37-kernel-carrier-level-3-5.md), [backlight](research/39-ndp-led-pwm-backlight-2026-11-20.md), [NFSB verifier](research/40-nfsb-mount-check-2026-11-20.md), [service manual](research/71-spn256e-service-manual-2026-12-22.md) |
| 55PUS8450/12 | `TPN256E` | `TPN256E_V056.010.032.001` | **REPORTED** | [USB root evidence](https://github.com/abbguslof/philips-titanos-tools/tree/main/evidence/tpn256e-variant), [portability](research/27-8450-portability.md); `/swdl` persistence is reported here and verified on the lab `55PUS8000/12` on the same firmware |
| 55PUS8500/62 | `TPN256E` | `TPN256E_V056.010.035.001` | **REPORTED** | [field report](research/74-tpn256e-55pus8500-62-root-swdl-persistence-2026-12-29.md); USB autoroot, `/swdl/telnet/telnetd` persistence with a USB-less `root_boot.log`, `customer_env.sh` not sourced; recovery and Dropbear untested |
| 50PUS7810/12 | `TPN256E` | `TPN256E_V056.010.026.001` | **REPORTED** | [field report](research/50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md), [CDP guide](guides/chrome-devtools-without-devview.md); USB autoroot and `customer_env.sh` persistence work; `/swdl/telnet/telnetd` hook absent; CDP shim without the DevView PIN; `boot0 == boot1`; notes 51–70 cover DevView, permissive v33, UART, SSH, Cactarium, firmware integrity, OTA persistence (035 is a full rebuild of 032), the live raw eMMC dump on 035, key handling (TEE vs normal-world), [libfwup signature-verify](research/64-libfwup-signature-verify-bypass-035-2026-12-14.md) (static analysis, untested), the [appmgr SHORTCUT null-deref workaround](research/65-appmgr-shortcut-null-deref-stop-workaround-2026-12-18.md), the [appmgr debug CLI unlock](research/66-appmgr-debug-cli-unlock-stdin-eof-2026-12-18.md), [WPE WebKit 2.42.5 bring-up](research/70-wpe-webkit-m3-bringup-and-activity-state-bits-2026-12-21.md), the [OpenCDM Widevine shim](research/68-opencdm-thunder-shim-widevine-ce-cdm-2026-12-21.md), [Panfrost option research](research/69-panfrost-option-research-2026-12-21.md), and the [TPN25.6E service manual](research/72-tpn256e-service-manual-2026-12-22.md) |
| 77OLED760/12 | `TPN258E` | `058.010.032.001` | **REPORTED** | [compatibility report](https://github.com/abbguslof/philips-titanos-tools/tree/main/evidence/tpn258e-77oled760); USB root, `/swdl`, SSH; recovery and update untested |
| 55PUS9050/12 | `TPN258E` | `TPN258E_V058.010.032.001` | **REPORTED** | [field report](https://github.com/abbguslof/philips-titanos-tools/issues/18); USB autoroot, `uid=0`, SELinux Enforcing; key-only Dropbear SSH; JointSpace v6 pairing/remote, direct app launch TESTED-NEGATIVE; Apps key opens AppManager `generic` with a local backend; hardware VP9 video decode via OMX/MFC reported, Opus not established; device-tree `NT72676`; RAM-only after USB removal, no `/swdl` persistence; cold-boot persistence, deep standby, downgrade and full eMMC recovery open |
| 55PML9019/12 | `TPN248E` | `248.010.000.121` | **REPORTED (control only)** | [Titan OS control report](research/47-titanos-control-field-reports-2026-11-22.md); JointSpace 6.1, Titan OS MQTT, DIAL, Nagra DRM; root untested |
| 77OLED759/12 | not reported | not reported | **REPORTED (control only)** | [Titan OS control report](research/47-titanos-control-field-reports-2026-11-22.md); JointSpace 6.1.0, HTTPS/Digest pairing, direct keys; root untested |
| 70PUS8108/60 | `TPN236E` | `TPN236E_V236.004.269.01` | **REPORTED** | [network surface](research/33-tpn236e-70pus8108-network-surface-2026-11-14.md); no root; `1926` auth gap; `:7788` closed; [TPN23.6E service manuals](research/73-tpn236e-service-manuals-2026-12-23.md) |
| 43PUS7608/12 | `TPN236E` | `236.006.169.001` | **REPORTED (root)** | [field scan](research/34-tpn236e-43pus7608-2026-11-14.md), [169.001 artifact](research/35-tpn236e-169001-static-2026-11-15.md), [RPC-injection root](research/42-tpn236e-43pus7608-rpc-injection-root-2026-11-21.md), [stick-free `nbrowser` CDP](research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md), [TPN23.6E service manuals](research/73-tpn236e-service-manuals-2026-12-23.md); physical USB flag -> CDP -> `idtv` injection -> root; stick-free persistence validated; `WRAPPER` shim gives stick-free CDP on the resident `nbrowser` after root; no remote entry |
| 55PUS8108/12 | `TPN236E` | `236.006.169.001` | **REPORTED** | [FZ1A field report](research/41-tpn236e-55pus8108-2026-11-21.md), [TPN23.6E service manuals](research/73-tpn236e-service-manuals-2026-12-23.md); fixed UID 0 command in two boots; native ARM probe ran; interactive access and restore open |
| 50PUS8909/12 | `TPN248E` | `TPN248E_V248.010.000.121` | **REPORTED / OPEN** | [field report](https://github.com/abbguslof/philips-titanos-tools/issues/10); JointSpace 6.1; USB autoroot failed; offline `ttyS0` getty and empty root password; 2026 build untested |
| 55PQS8501/12 | `TPN266E` | `TV_NT72690E_2026_4K/066.002.126.131` | **REPORTED** | [SELinux exec-transition note](research/49-nt72690e-2026-selinux-exec-transition-2026-11-24.md); USB autoroot and `/swdl/telnet/telnetd` persistence worked unmodified on the new 2026 `NT72690E` generation; cloud-first `idtv`; display takeover TESTED-NEGATIVE |

## What the status labels mean

- **VERIFIED (lab)**: reproduced on the tested TV or checked against the
  shipped artifact.
- **REPORTED**: tested on hardware by an external contributor, with the unit
  and firmware named. Not independently reproduced by the maintainer.
- **REPORTED (control only)**: the report covers local JointSpace, MQTT, DIAL,
  or remote-control behavior, not root or recovery.
- **OPEN**: unresolved or not tested.

If your model is missing, open a
[field report](https://github.com/abbguslof/philips-titanos-tools/issues/new/choose)
with the model, chassis, firmware, and what worked or failed. Include whether
the unit is still on the stock firmware and whether you can restore it.
