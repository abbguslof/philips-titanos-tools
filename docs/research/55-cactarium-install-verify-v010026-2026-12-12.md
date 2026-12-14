# Cactarium replacement launcher: deploys on `TPN256E_V056.010.026.001`

Status: **REPORTED (external, verified by this reporter).** Pedram Teymoori's
[`cactarium`](https://github.com/pedramteymoori/cactarium) dashboard + Home
Assistant bridge + replacement home-screen was published as a port of
Rory Gallagher's [`glasshouse`](https://github.com/rorygallagher2024/glasshouse)
to Philips TitanOS. The author's compatibility note names
`55PUS8450/12` firmware `TPN256E_V056.010.032.001` as the only confirmed TV.
This note reports a second confirmed install on a different chassis and
firmware in the same TPN256E family.

Target:

| Field | Value |
| :--- | :--- |
| Model | Philips `50PUS7810/12` |
| Chassis | `TPN256E` |
| Firmware | `TPN256E_V056.010.026.001` (build `2026-07-01`) |
| Kernel | `6.1.124-gd063554eebf5-ab6 aarch64` |
| JointSpace API | `6.1.0`, `country: "Finland"` |
| Scope | Owner-authorized runtime install. Flash is untouched. |

## Prerequisites on this unit

| Item | Source |
| :--- | :--- |
| Persist-root telnet `:2323` | doc 06 / `payloads/persist_root.sh` |
| Dropbear SSH `:2222` with key auth | doc 23 verified again in doc 54 |
| v33 all-permissive SELinux policy loaded at boot | doc 15 / doc 52 |
| JointSpace app secret | **supplied by user, not shipped** — the well-known community value published in Home Assistant's `philips_js` and `haphilipsjs` works here, same as doc 08 reports |

## Install

Exactly what the Cactarium README's quick-start describes:

```
server/deploy.sh 192.0.2.10
```

The script:

1. Detects `aarch64` → arm64 build target.
2. `go build` (host, `CGO_ENABLED=0 GOOS=linux GOARCH=arm64`).
3. `ssh host 'cat > …new'` streams the binary.
4. `sha256sum` verifies on the TV.
5. `mv` atomically installs, starts `cactariumctl restart`.
6. Waits up to 10 s for `GET /api/state` to answer.

Pairing: open `http://<tv>:8090/`, Server tab, paste the app secret, press
Start pairing, type the PIN shown on the TV, press Finish. `config.json`
captures the pairing credentials (mode 0600, atomic write). Credentials in
this reporter's config.json are not published.

Boot persistence: `server/deploy.sh <tv-ip> --enable-boot` inserts a block
before the busybox anchor in `root_boot.sh`. This is the same anchor the
doc-23 opt-block uses, and the Cactarium block comes **after** it, so both
blocks coexist without touching each other's territory.

Launcher: `server/deploy.sh <tv-ip> --install-home` copies the TV's
`/mtd_apexe/board/mframework/webui/PHI/page` to `/swdl/UI/page`, relabels
every file to `default_t` so the browser can read it, and adds a one-line
hook to `index.html` so it loads `phi-hook.js`. On the next **cold boot**
(not standby), the ext4 partition `/dev/nvt-part-name/sw_dl` mounts over
`PHI/page`; the TV's browser then loads the modified tree instead.

## Cold-boot result

| Check | Result |
| :--- | :--- |
| `PHI/page` mount | `/dev/nvt-part-name/sw_dl on /mtd_apexe/board/mframework/webui/PHI/page type ext4 (rw,seclabel,relatime)` |
| Dropbear `:2222` | listening (pid 1749) |
| Cactarium `:8090` | listening (supervisor 1827, server 1836) |
| Telnet `:2323` | listening |
| CDP `:9222` from doc 50 shim | listening |
| JointSpace `:1925`/`:1926` | listening |
| Cactarium `/api/state` | `tv.paired: true`, `tv.reachable: true` |
| phi-hook `list-sources` | `n: 5` (TV, HDMI 1..4) |
| phi-hook `list-apps` | `n: 18`; sample app country `"FI"`; includes Netflix, Prime Video, Disney+, with `appIconURI` pointing at `/mtd_apdat/IHS/HomeMenu/current/app/icon/` and resolution tags `"720p"` |
| phi-hook `wake` on boot | `reason: boot` |
| phi-hook `show` | `reason: wake`, layer `page` |
| HOME key test (remote) | launcher shows over any source |

Full boot event tail: [evidence/.../cactarium-cold-boot.txt](https://github.com/abbguslof/philips-titanos-tools/blob/main/evidence/tpn256e-50pus7810-v010026/cactarium-cold-boot.txt).

## Observations specific to V056.010.026.001

- The `--install-home` SELinux relabel step is necessary here for the same
  reason the Cactarium `docs/launcher.md` names: `/swdl` ships files with no
  SELinux label (`unlabeled_t`) and the TV's browser cannot read those.
- The TV's own app list (`appCountry: "FI"`) is populated **before** the
  launcher's first `list-apps`, so with an empty `launcher.apps` the Cactarium
  app row is identical to the stock TitanOS home's app row. No extra catalog
  fetch is needed for this basic case; catalog model + firmware are only
  needed when `launcher.apps` names custom codes.
- The TV's `JsApp` binary at `/mtd_apexe/board/bin/JsApp` is the JointSpace
  server, built against `libmicrohttpd.so.12` + `libyajl.so.2` +
  `libmbedcrypto.so.16` + `libxtv.so`. `pgrep` for `:1925` and `:1926` both
  resolve to pid 1011 on this unit.
- Load average during the boot storm sits around 10 for ~90 s, then falls to
  under 2 once the launcher's first apps row has rendered. This is the same
  boot-storm load observed before Cactarium was installed; Cactarium adds
  negligible CPU at idle.
- Memory after full boot: 589 MB used, 788 MB available (of 1,464 MB total).
  `free` on this unit shows ~250 MB more available than a stock boot with
  the perf-kill customer_env block from the doc-50 install; Cactarium's
  server idles around 15 MB RSS.

## Rollback

| Target | Command |
| :--- | :--- |
| Cactarium server only (one boot) | `touch /mtd_rwarea/apdat/opt/disabled` is doc 23's SSH kill switch; Cactarium's own kill switch is `server/deploy.sh <tv> --disable-boot` |
| Launcher hook | `server/deploy.sh <tv> --remove-home-line` (puts the stock `index.html` back from `.orig`), then cold boot |
| Launcher tree | `server/deploy.sh <tv> --remove-home` (deletes `/swdl/UI`), then cold boot |
| Everything incl. SSH | restore the pre-ssh `root_boot.sh` backup doc-23's opt-block install made |

## Open

- Byte-identical reproduction of the Go `cactarium-linux-arm64` binary
  across Go toolchain minor versions. Expected not to hold; not a regression.
- Finnish catalog locale not tested (default `NL`/`nl` used); the
  `country: "Finland"` from JointSpace is unaffected.
