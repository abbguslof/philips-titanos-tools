# Chrome DevTools against the TV launcher, without the DevView PIN

Status: **REPORTED** on `50PUS7810/12` (`TPN256E`, `V056.010.026.001`). See
[the field report](../research/50-tpn256e-50pus7810-v010026-cdp-2026-12-11.md).

The Titan OS vendor flow requires a PIN pairing through the Partner Portal
(reviewed/approved per developer) to enable the DevView app's "Enable Debug
Mode" toggle, which then flips the launcher browser into CDP mode on `:7001`.
This guide bypasses that server-side gate on an owner-authorized TV by
exporting a single environment variable from the already-documented
`customer_env.sh` persistence hook.

**You need root persistence installed first.** See [persistent-root.md](persistent-root.md).

## Requirements

- Root persistence hook installed from `payloads/persist_root.sh` (writes to
  `/mtd_rwarea/apdat/`).
- Linux PC on the same LAN as the TV.
- A modern Chromium-based browser on the PC (Chrome or Edge, any recent
  version).
- `socat` on the PC (`apt install socat` / `pacman -S socat`).
- `base64` on the TV (shipped by the autoroot busybox, verified).

## Install (reversible)

From the root shell (`nc <TV_IP> 2323` or the installed persistent one),
with the PC-side payload file already at `payloads/browser_wrap.sh` in this
repo:

1. **Transfer `browser_wrap.sh` to the TV.** The transfer-methods memo in the
   per-report evidence lists several options; the two reliable ones are:

   - **TV httpd + PC wget** (fastest, 2–5 MB/s on `wlan0`):
     ```sh
     # on the TV
     /usr/sbin/iptables -w 5 -I INPUT 1 -p tcp --dport 8081 -j ACCEPT
     /tmp/busybox httpd -p 8081 -h / &
     # on the PC
     wget -O browser_wrap.sh http://<TV_IP>:8081/path/to/your/copy
     ```
   - **base64 heredoc over the root shell** (no extra port):
     ```sh
     # on the PC
     base64 -w 72 payloads/browser_wrap.sh > upload.b64
     # then stream each 72-char line into:
     #   printf '%s\n' '<line>' >> /tmp/_up.b64
     # on the TV, then
     base64 -d /tmp/_up.b64 > /mtd_rwarea/apdat/browser_wrap.sh
     sha256sum /mtd_rwarea/apdat/browser_wrap.sh   # verify against the PC-side sha
     chmod +x /mtd_rwarea/apdat/browser_wrap.sh
     ```

2. **Back up and append to `customer_env.sh`.** A ready-to-cat snippet is in
   `evidence/tpn256e-50pus7810-v010026/customer_env.sh.additions`:

   ```sh
   cp -a /mtd_rwarea/apdat/customer_env.sh /mtd_rwarea/apdat/customer_env.sh.pre9222
   cat /tmp/customer_env.sh.additions >> /mtd_rwarea/apdat/customer_env.sh
   ```

   The additions export `WRAPPER=/mtd_rwarea/apdat/browser_wrap.sh` and
   background a delayed `iptables -I INPUT 1 -p tcp --dport 9222 -j ACCEPT`
   (same wait-for-`/tmp/ntkdriver_completed` pattern `root_boot.sh` uses, so
   the rule survives the boot `iptables_conf.sh` flush).

3. **Open `:9222` on the running TV too**, so you do not have to reboot to
   test the firewall path:
   ```sh
   /usr/sbin/iptables -w 5 -C INPUT -p tcp --dport 9222 -j ACCEPT 2>/dev/null \
     || /usr/sbin/iptables -w 5 -I INPUT 1 -p tcp --dport 9222 -j ACCEPT
   ```

4. **Respawn the launcher browser** (framework-daemon re-launches it through
   the WRAPPER env now exported by customer_env.sh):
   ```sh
   kill -9 $(pgrep -f 'bin/browser.out' | head -1)
   # wait a few seconds; a fresh browser.out comes up with the CDP flags.
   tr '\0' ' ' < /proc/$(pgrep -f 'bin/browser.out' | head -1)/cmdline; echo
   # should show:
   # ./bin/browser.out --remote-debugging-port=9222 --remote-debugging-address=0.0.0.0 --remote-allow-origins=*
   ```

   A cold reboot achieves the same without the kill.

## Connect from the PC

CDP WebSocket `ws://<TV_IP>:9222/devtools/*` is reachable now, but modern
Chromium frontends refuse to open DevTools against a non-loopback origin even
when the target sends `--remote-allow-origins=*`. The one-line fix is a local
reverse proxy:

```sh
# on the PC
socat TCP-LISTEN:9222,fork,reuseaddr TCP:<TV_IP>:9222 &
```

Then:

1. Open `chrome://inspect/devices` (Chrome) or `edge://inspect/devices` (Edge).
2. Click **Configure…** and add `127.0.0.1:9222`.
3. Enable **Discover network targets**.
4. The TV launcher page (`TPV TV`, `file:///usr/opera/browser_dir/pages/ui/page/index.html`)
   appears under the `#127.0.0.1` header. Click **inspect**.

You now have the full DevTools frontend (Elements, Console, Network, Sources,
Application) against the TV launcher UI, with no PIN exchange.

If the launcher page's DOM/viewport appears blank, press **Power** on the
remote to wake the TV from standby. The browser process runs even in standby;
only the display renderer is gated by power state.

## Caveat per the Titan docs

The Titan OS docs note that Chrome 135+ shows empty **Network Throttling** and
**Local Storage** panels against this TV's embedded Chromium (`OMI/4.24`,
Chromium `122.0.6261.128`-era). Their workaround is a specific older build:

```sh
npx @puppeteer/browsers install chrome@134
```

The CDP protocol itself keeps working on newer Chrome/Edge; only those two
DevTools panels degrade.

## 2023 TPN236E (`nbrowser` launcher)

On the reported `43PUS7608/12` (`TPN236E`, `236.006.169.001`), the PHI launcher
is `nbrowser`, not `./bin/browser.out`. `payloads/browser_wrap.sh` matches
`*/browser.out` only and gives no CDP here. Use `payloads/nbrowser_wrap.sh`
instead, on port `:7788`, and export it with the `exec /bin/sh` form:

```sh
if [ -x /mtd_rwarea/apdat/nbrowser_wrap.sh ] && [ ! -f /mtd_rwarea/apdat/nbrowser_wrap_off ]; then
    export WRAPPER="exec /bin/sh /mtd_rwarea/apdat/nbrowser_wrap.sh"
fi
```

Do not pass `--remote-debugging-address` to `nbrowser` on this build; it stops
the launcher from starting. The vendor INPUT chain already accepts tcp 7788 and
9222; see [doc 67](../research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md)
for the four pitfalls, the LAN lock rule, and the rollback.

## Rollback

```sh
mv /mtd_rwarea/apdat/customer_env.sh.pre9222 /mtd_rwarea/apdat/customer_env.sh
rm /mtd_rwarea/apdat/browser_wrap.sh
# cold boot
```

Removes the WRAPPER override, the 9222 firewall rule's delayed add, and the
shim. `:2323` persistent root stays because `root_boot.sh` is independent.

The USB autoroot stick remains independent recovery regardless of this hook's
state.

## Threat-model note

CDP on `:9222` accepts any LAN connection by default. On a trusted home
network this is usually fine; on an open network, consider either:

- keeping the firewall rule closed and only opening `:9222` on demand, or
- binding the shim to `127.0.0.1` instead of `0.0.0.0` and reaching it via
  port-forwarding from a trusted host, or
- combining with the `socat` proxy pattern above but running it only on
  localhost while a VPN handles the LAN hop.

The shim here deliberately uses `--remote-debugging-address=0.0.0.0` because
the typical usecase is a developer laptop on the same Wi-Fi. Edit the shim if
your threat model differs.
