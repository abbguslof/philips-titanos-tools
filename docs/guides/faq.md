# FAQ

Short answers. The linked pages carry the evidence and the limits.

## Is this a remote exploit?

No. The tested `55PUS8000/12` path needs a USB stick and a cold boot. The 2023
`TPN236E` field reports found no network entry vector.

## Does it work on my Philips TV?

Check the [model table](../models.md). The `55PUS8000/12` is
the verified lab. `55PUS8450/12`, `55PUS8500/62`, `50PUS7810/12`, `77OLED760/12`,
`55PUS9050/12`, `70PUS8108/60`, `43PUS7608/12`, `55PUS8108/12`,
`55PQS8501/12`, and `50PUS8909/12` are external reports with different
limits. Do not copy the 8000 bootchain or kernel carrier to a field unit.

## Will it brick my TV?

Risk exists. The tested unit has a full eMMC backup and a same-byte restore.
Corrupted-image recovery and boot-area selection are still gates. Do not write
a boot image without a tested recovery.

## Does it bypass DRM, Widevine, or the cloud?

No. DRM and secure-world keys are out of scope. This is owner-authorized root
and research on hardware you control.

## Is this a hacking repo?

It is an owner-authorized jailbreak, root, and reverse-engineering repo. It
does not provide a remote exploit, a third-party cloud bypass, or a vendor
firmware mirror. "Hacking" is a search term, not a target.

## Which firmware is tested?

- `55PUS8000/12`: `TPN256E_V056.010.032.001` (lab, since December 2026), earlier `TPA256E_V056.002.236.191`
- `55PUS8450/12`: `TPN256E_V056.010.032.001`
- `55PUS8500/62`: `TPN256E_V056.010.035.001`
- `50PUS7810/12`: `TPN256E_V056.010.026.001`
- `77OLED760/12`: `058.010.032.001`
- `55PUS9050/12`: `TPN258E_V058.010.032.001`
- `70PUS8108/60`: `TPN236E_V236.004.269.01`
- `43PUS7608/12`: `236.006.169.001`
- `55PUS8108/12`: `TPN236E_V236.006.169.001`
- `55PQS8501/12`: `TV_NT72690E_2026_4K/066.002.126.131`
- `50PUS8909/12`: `TPN248E_V248.010.000.121`

Firmware-specific details stay firmware-specific. A hook or offset on one build
is not a family fact.

## What is FreeTitan?

[FreeTitan](https://github.com/abbguslof/freetitan) is the experimental
product layer for a rooted Titan OS TV: local home, phone remote, Apple Home,
Home Assistant, setup wizard, and custom UI. The same maintainer runs it as a separate sister
project on top of this toolkit's root path and static BusyBox. The toolkit
keeps the research, root path, and WPE launcher building blocks so you can
build your own page or a different launcher. Report FreeTitan Home, server,
setup, and app issues in the FreeTitan repository.

## Why not a custom OS?

This repo stops at research, root, and the WPE launcher building blocks.
FreeTitan owns the custom userspace and product layer. Do not write boot areas
or replace the signed boot chain for either project; see
[recovery gate](recovery-gate.md).

## What is Level 3.5?

Runtime kernel primitives on the owned lab: `kallsyms`, controlled read/write,
verifier inspection, and hardware control. The `ndp_logo` carrier, the runtime
verifier patch, the NFSB mount-path check, the full NFSB dm mapping, the
dm-verity data path, a custom NFSB mount, and the `ndp_led` backlight are
verified. The Level 4 boot chain is mapped; the A/B switch to slot 0 is
TESTED-NEGATIVE (slot 0 is not licensed). The recovery is p9 DBFG 2 and
`EXT_CSD 0x50`. See the
[Level 4 map](../research/46-level4-boot-chain-map-2026-11-22.md),
[the A/B failure](../research/48-ab-switch-failure-2026-11-22.md), the
[deep jailbreak roadmap](../research/25-deep-jailbreak-roadmap.md), and the
[carrier page](../research/37-kernel-carrier-level-3-5.md).

## Where do I start?

Read [SECURITY.md](https://github.com/abbguslof/philips-titanos-tools/blob/main/SECURITY.md) first. Then use [USB autoroot](usb-autoroot.md),
[persistent root](persistent-root.md), and [restore to stock](restore-to-stock.md).
For a new model, open a [field report](https://github.com/abbguslof/philips-titanos-tools/issues/new/choose).
