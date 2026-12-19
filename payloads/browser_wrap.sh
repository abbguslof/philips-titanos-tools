#!/bin/sh
# Chrome DevTools Protocol (CDP) injector shim for Titan OS browsers.
#
# Titan OS launcher scripts invoke their browser binary through a WRAPPER
# environment variable that defaults to `exec`:
#
#     : ${WRAPPER:=exec}
#     ...
#     $WRAPPER ./bin/browser.out
#
# This file is the shim pointed at by
#     export WRAPPER=/mtd_rwarea/apdat/browser_wrap.sh
# from customer_env.sh (the already-documented persistent-root hook).
#
# When the launcher runs `$WRAPPER ./bin/browser.out`, the shell expands to
#   /mtd_rwarea/apdat/browser_wrap.sh ./bin/browser.out
# and this script re-execs the real binary with CDP enabled on LAN :9222:
#
#   --remote-debugging-port=9222        bind the debugger
#   --remote-debugging-address=0.0.0.0  accept non-loopback (LAN) connections
#   --remote-allow-origins=*            Chromium 111+ origin check
#
# Verified on 50PUS7810/12, TPN256E_V056.010.026.001, 2026-12-11. Should carry
# to any TPN256E/TPN266E/TPN258E firmware whose browser launcher keeps the
# `: ${WRAPPER:=exec}` pattern. Confirm against the firmware's actual
# run_browser.sh / nvt_opera*.sh before trusting it.
#
# Only the TPV Vewd/Opera engine (./bin/browser.out, the TV launcher UI) gets
# the CDP flag. nbrowser and the simple/*.sh demos pass through unchanged.
# TPN256E units do not need CDP on nbrowser. On 2023 TPN236E units the PHI
# launcher is nbrowser; it accepts --remote-debugging-port=7788 but not
# --remote-debugging-address on that build. Use payloads/nbrowser_wrap.sh and
# docs/research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md for that path.
#
# PLEASE NOTE: this exposes CDP on port 9222 to every host on your LAN.
# CDP permits full control of the launcher UI, including evaluating arbitrary
# JavaScript and reading storage. Open :9222 only on trusted networks, or
# combine with a PC-side localhost reverse proxy; see
# docs/guides/chrome-devtools-without-devview.md.

case "$1" in
    */browser.out)
        exec "$@" \
            --remote-debugging-port=9222 \
            --remote-debugging-address=0.0.0.0 \
            --remote-allow-origins=*
        ;;
    *)
        exec "$@"
        ;;
esac
