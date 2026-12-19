#!/bin/sh
# Chrome DevTools Protocol (CDP) shim for the resident `nbrowser` launcher on
# 2023 TPN236E units (reported 43PUS7608/12, firmware 236.006.169.001).
#
# Point WRAPPER at /bin/sh running this script from customer_env.sh:
#
#     export WRAPPER="exec /bin/sh /mtd_rwarea/apdat/nbrowser_wrap.sh"
#
# Use `exec /bin/sh <script>`, not the bare script path: the apdat copy is
# idtv_data_t while the vendor launcher runs as nvtopera_t. The vendor line
# `$WRAPPER ./bin/nbrowser` then word-splits the export and this script receives
# `$1=./bin/nbrowser`.
#
# Do not add --remote-debugging-address on this Opera/OMI nbrowser build; it
# stops the launcher from starting. Without the flag nbrowser listens on
# 0.0.0.0:7788. The vendor INPUT chain already accepts tcp 7788 and 9222.
#
# PLEASE NOTE: this exposes CDP on port 7788 to every host on your LAN.
# To block LAN access while keeping the Dropbear -L forward working:
#     iptables -I INPUT 1 -p tcp --dport 7788 ! -i lo -j DROP
# See docs/research/67-tpn236e-43pus7608-nbrowser-cdp-2026-12-19.md.

case "$1" in
    */nbrowser|nbrowser)
        exec "$@" --remote-debugging-port=7788
        ;;
    *)
        exec "$@"
        ;;
esac
